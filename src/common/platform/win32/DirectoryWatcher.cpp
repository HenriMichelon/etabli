module;
#include <windows.h>
module etabli.directory_watcher;

import std;
import etabli.log;

namespace etabli {
    bool DirectoryWatcher::configurationReady() const { return true; }

    DirectoryWatcher::DirectoryWatcher(
        const std::filesystem::path &root,
        Options configuration)
        : options{std::move(configuration)},
          directoryPath{std::filesystem::weakly_canonical(std::filesystem::absolute(root)).string()},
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
            worker = std::thread([this] { run(); });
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
        const auto name = std::filesystem::path{directoryPath}.wstring();
        const auto ioEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (!ioEvent) {
            rescan();
            Log::warning("DirectoryWatcher: CreateEvent failed");
            return;
        }
        bool hadRoot{false};
        std::set<std::string> directories;
        const auto rememberTree = [&](const std::string &relative) {
            std::error_code error;
            const auto path = std::filesystem::path{directoryPath} / relative;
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
                const auto name = entry.path().lexically_relative(directoryPath).generic_string();
                if (entry.is_symlink(error)) {
                    iterator.disable_recursion_pending();
                } else if (entry.is_directory(error)) {
                    directories.insert(name);
                    if (!options.recursive || isIgnored(name, true)) {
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
                name.c_str(),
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
                    auto relative = std::filesystem::path{std::wstring{
                                                              info->FileName,
                                                              info->FileNameLength / sizeof(wchar_t)}}
                                        .generic_string();
                    const auto attributes = GetFileAttributesW(
                        (std::filesystem::path{directoryPath} / relative).c_str());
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
                    if (!info->NextEntryOffset) {
                        break;
                    }
                    offset += info->NextEntryOffset;
                }
            }
            CloseHandle(directory);
            if (!stopped) {
                hadRoot = false;
                rescan();
                if (WaitForSingleObject(stopEvent, 250) == WAIT_OBJECT_0) {
                    break;
                }
            }
        }
        CloseHandle(ioEvent);
    }
}
