/*
 * GNU LGPL v3 with AI Restrictions
 * Copyright (c) 2026-present, Henri Michelon
 *
 * This software is licensed under the GNU Lesser General Public
 * License version 3 (LGPL v3), with additional restrictions
 * prohibiting its use for training or improving artificial
 * intelligence and machine learning systems.
 *
 * Commercial use, modification, and redistribution are permitted,
 * subject to the terms and conditions of the license.
 *
 * This software is provided "AS IS", without warranty of any kind.
 *
 * See the LICENSE file at the root of this repository for
 * the complete license terms and conditions.
 */

module;
#include <windows.h>
module etabli.directory_watcher;

import std;
import etabli.log;

namespace etabli {
    namespace {
        std::optional<std::string> getRelativePathUtf8(const std::filesystem::path &path) {
            try {
                const auto utf8 = path.generic_u8string();
                return std::string{utf8.begin(), utf8.end()};
            } catch (const std::system_error &error) {
                Log::warning("DirectoryWatcher: Could not convert an entry path to UTF-8: ", error.what());
                return {};
            }
        }
    }

    bool DirectoryWatcher::configurationReady() const { return true; }

    DirectoryWatcher::DirectoryWatcher(
        const std::filesystem::path &root,
        Options configuration)
        : options{std::move(configuration)},
          directoryPath{[&root] {
              const auto utf8 = std::filesystem::weakly_canonical(std::filesystem::absolute(root)).u8string();
              return std::string{utf8.begin(), utf8.end()};
          }()},
          ignores{options.ignoredPaths} {
        stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!stopEvent) {
            throw std::runtime_error("DirectoryWatcher: CreateEvent failed");
        }
        try {
            start();
        } catch (...) {
            CloseHandle(stopEvent);
            throw;
        }
    }

    DirectoryWatcher::~DirectoryWatcher() { stop(); }

    void DirectoryWatcher::start() {
        if (!worker.joinable() && !stopped) {
            worker = std::thread([this] {
                try {
                    run();
                } catch (const std::exception &error) {
                    Log::warning("DirectoryWatcher: Monitoring stopped: ", error.what());
                    rescan();
                }
            });
        }
    }

    void DirectoryWatcher::stop() noexcept {
        if (stopped.exchange(true)) {
            return;
        }
        SetEvent(stopEvent);
        if (worker.joinable()) {
            worker.join();
        }
        CloseHandle(stopEvent);
    }

    void DirectoryWatcher::run() {
        const auto root = std::filesystem::u8path(directoryPath);
        const auto closeHandle = [](HANDLE handle) { CloseHandle(handle); };
        const auto ioEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!ioEvent) {
            rescan();
            Log::warning("DirectoryWatcher: CreateEvent failed");
            return;
        }
        const std::unique_ptr<void, decltype(closeHandle)> ioEventOwner{ioEvent, closeHandle};
        bool hadRoot{false};
        std::set<std::string> directories;
        const auto rememberTree = [&](const std::string &relative) {
            std::error_code error;
            const auto path = root / std::filesystem::u8path(relative);
            if (!relative.empty()) {
                directories.insert(relative);
            }
            auto iterator = std::filesystem::recursive_directory_iterator{
                path,
                std::filesystem::directory_options::skip_permission_denied,
                error};
            const auto end = std::filesystem::recursive_directory_iterator{};
            while (!stopped && iterator != end && !error) {
                const auto entry = *iterator;
                if (entry.is_symlink(error)) {
                    iterator.disable_recursion_pending();
                } else if (entry.is_directory(error)) {
                    const auto name = getRelativePathUtf8(entry.path().lexically_relative(root));
                    if (name) {
                        directories.insert(*name);
                    }
                    if (!name || !options.recursive || isIgnored(*name, true)) {
                        iterator.disable_recursion_pending();
                    }
                }
                iterator.increment(error);
            }
            if (error) {
                rescan();
            }
        };
        while (!stopped) {
            const auto directory = CreateFileW(
                root.c_str(),
                FILE_LIST_DIRECTORY,
                FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                nullptr,
                OPEN_EXISTING,
                FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OVERLAPPED,
                nullptr);
            if (directory == INVALID_HANDLE_VALUE) {
                if (hadRoot) {
                    rescan();
                    hadRoot = false;
                }
                if (WaitForSingleObject(stopEvent, 250) == WAIT_OBJECT_0) {
                    break;
                }
                continue;
            }
            std::unique_ptr<void, decltype(closeHandle)> directoryOwner{directory, closeHandle};
            directories.clear();
            rememberTree("");
            if (!hadRoot) {
                rescan();
                hadRoot = true;
            }
            alignas(DWORD) BYTE buffer[65536];
            while (!stopped) {
                ResetEvent(ioEvent);
                OVERLAPPED overlapped{};
                overlapped.hEvent = ioEvent;
                if (!ReadDirectoryChangesW(
                        directory,
                        buffer,
                        sizeof(buffer),
                        options.recursive,
                        filter,
                        nullptr,
                        &overlapped,
                        nullptr)) {
                    rescan();
                    break;
                }
                const HANDLE handles[]{stopEvent, ioEvent};
                const auto result = WaitForMultipleObjects(2, handles, FALSE, INFINITE);
                DWORD bytes{0};
                if (result != WAIT_OBJECT_0 + 1) {
                    CancelIoEx(directory, &overlapped);
                    (void)GetOverlappedResult(directory, &overlapped, &bytes, TRUE);
                    break;
                }
                if (!GetOverlappedResult(directory, &overlapped, &bytes, FALSE)) {
                    rescan();
                    break;
                }
                if (!bytes) {
                    rescan();
                    continue;
                }
                for (DWORD offset = 0; offset < bytes;) {
                    const auto *info = reinterpret_cast<const FILE_NOTIFY_INFORMATION *>(buffer + offset);
                    offset = info->NextEntryOffset ? offset + info->NextEntryOffset : bytes;
                    const std::filesystem::path relativePath{
                        std::wstring_view{info->FileName, info->FileNameLength / sizeof(wchar_t)}};
                    const auto name = getRelativePathUtf8(relativePath);
                    if (!name) {
                        rescan();
                        continue;
                    }
                    const auto &relative = *name;
                    const auto attributes = GetFileAttributesW((root / relativePath).c_str());
                    bool directoryEntry = attributes != INVALID_FILE_ATTRIBUTES &&
                                          (attributes & FILE_ATTRIBUTE_DIRECTORY);
                    uint32 kinds{0};
                    switch (info->Action) {
                    case FILE_ACTION_ADDED:
                        kinds = ADDED;
                        break;
                    case FILE_ACTION_REMOVED:
                        kinds = REMOVED;
                        directoryEntry = directories.contains(relative);
                        break;
                    case FILE_ACTION_MODIFIED:
                        kinds = MODIFIED;
                        break;
                    case FILE_ACTION_RENAMED_OLD_NAME:
                        kinds = RENAMED | REMOVED;
                        directoryEntry = directories.contains(relative);
                        break;
                    case FILE_ACTION_RENAMED_NEW_NAME:
                        kinds = RENAMED | ADDED;
                        break;
                    default:
                        rescan();
                        break;
                    }
                    if (kinds) {
                        record(relative, kinds, directoryEntry);
                    }
                    if (directoryEntry && (kinds & REMOVED)) {
                        std::erase_if(directories, [&](const auto &name) {
                            return name == relative || name.starts_with(relative + "/");
                        });
                    }
                    if (directoryEntry && (kinds & ADDED)) {
                        if (!isIgnored(relative, true)) {
                            rememberTree(relative);
                        } else {
                            directories.insert(relative);
                        }
                    }
                }
            }
            directoryOwner.reset();
            if (!stopped) {
                hadRoot = false;
                rescan();
                if (WaitForSingleObject(stopEvent, 250) == WAIT_OBJECT_0) {
                    break;
                }
            }
        }
    }
}
