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
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <poll.h>
#include <sys/inotify.h>
#include <unistd.h>
module etabli.directory_watcher;

import std;
import etabli.log;

namespace etabli {
    bool DirectoryWatcher::configurationReady() const { return installedGeneration.load() == generation; }

    DirectoryWatcher::DirectoryWatcher(
        const std::filesystem::path &root,
        Options configuration)
        : options{std::move(configuration)},
          directoryPath{std::filesystem::weakly_canonical(std::filesystem::absolute(root)).string()},
          ignores{options.ignoredPaths} {
        if (pipe2(pipeFd, O_CLOEXEC | O_NONBLOCK) == -1) {
            throw std::runtime_error("DirectoryWatcher: pipe2 failed");
        }
        try {
            start();
        } catch (...) {
            ::close(pipeFd[0]);
            ::close(pipeFd[1]);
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
        const char byte = 1;
        (void)::write(pipeFd[1], &byte, 1);
        if (worker.joinable()) {
            worker.join();
        }
        ::close(pipeFd[0]);
        ::close(pipeFd[1]);
    }

    void DirectoryWatcher::run() {
        int fd{-1};
        try {
            std::map<int, std::string> watches;
            std::set<std::string> watched;
            auto revision = configurationGeneration();
            bool rebuild{true}, hadRoot{false}, failed{false}, configurationChanged{false};
            auto retryAt = std::chrono::steady_clock::now();
            constexpr uint32 mask = IN_CLOSE_WRITE | IN_MODIFY | IN_ATTRIB | IN_CREATE | IN_DELETE | IN_MOVED_TO |
                                    IN_MOVED_FROM | IN_DELETE_SELF | IN_MOVE_SELF | IN_ONLYDIR | IN_DONT_FOLLOW;
            const auto add = [&](const std::string &relative) {
                if (watched.contains(relative) || (!relative.empty() && isIgnored(relative, true))) {
                    return;
                }
                const auto path = std::filesystem::path{directoryPath} / relative;
                const auto wd = inotify_add_watch(fd, path.c_str(), mask);
                if (wd == -1) {
                    if (errno != ENOENT && errno != ENOTDIR) {
                        if (!failed) {
                            Log::warning("DirectoryWatcher: cannot watch ", path.string(), ": ", std::strerror(errno));
                        }
                        failed = true;
                        rescan();
                    }
                    return;
                }
                watches[wd] = relative;
                watched.insert(relative);
            };
            const auto addTree = [&](const std::string &relative) {
                add(relative);
                if (!options.recursive || !watched.contains(relative)) {
                    return;
                }
                std::error_code error;
                auto iterator = std::filesystem::recursive_directory_iterator{
                    std::filesystem::path{directoryPath} / relative,
                    std::filesystem::directory_options::skip_permission_denied,
                    error};
                const auto end = std::filesystem::recursive_directory_iterator{};
                while (!stopped && iterator != end && !error) {
                    const auto entry = *iterator;
                    const auto name = entry.path().lexically_relative(directoryPath).generic_string();
                    if (entry.is_symlink(error)) {
                        iterator.disable_recursion_pending();
                    } else if (entry.is_directory(error)) {
                        if (isIgnored(name, true)) {
                            iterator.disable_recursion_pending();
                        } else {
                            add(name);
                        }
                    }
                    iterator.increment(error);
                }
                if (error) {
                    rescan();
                }
            };
            alignas(inotify_event) char buffer[65536];
            while (!stopped) {
                const auto currentRevision = configurationGeneration();
                if (revision != currentRevision) {
                    rebuild = true;
                    revision = currentRevision;
                    configurationChanged = true;
                }
                if (rebuild) {
                    const bool wasMonitoring = fd != -1 && hadRoot;
                    if (fd != -1) {
                        ::close(fd);
                    }
                    fd = inotify_init1(IN_CLOEXEC | IN_NONBLOCK);
                    if (fd == -1) {
                        throw std::runtime_error("DirectoryWatcher: inotify_init1 failed");
                    }
                    watches.clear();
                    watched.clear();
                    failed = false;
                    addTree("");
                    installedGeneration.store(revision);
                    const bool hasRoot = watched.contains("");
                    if (wasMonitoring || hadRoot != hasRoot || configurationChanged) {
                        rescan();
                    }
                    configurationChanged = false;
                    hadRoot = hasRoot;
                    rebuild = false;
                }
                pollfd descriptors[]{{fd, POLLIN, 0}, {pipeFd[0], POLLIN, 0}};
                const auto ready = ::poll(descriptors, 2, 250);
                if (ready < 0) {
                    if (errno == EINTR) {
                        continue;
                    }
                    throw std::runtime_error("DirectoryWatcher: poll failed");
                }
                if (descriptors[1].revents) {
                    break;
                }
                if (!(descriptors[0].revents & POLLIN)) {
                    if (!watched.contains("")) {
                        rebuild = true;
                    }
                    if (failed && std::chrono::steady_clock::now() >= retryAt) {
                        rescan();
                        addTree("");
                        retryAt = std::chrono::steady_clock::now() + std::chrono::seconds{2};
                    }
                    continue;
                }
                for (auto length = ::read(fd, buffer, sizeof(buffer)); length > 0 && !stopped;
                     length = ::read(fd, buffer, sizeof(buffer))) {
                    for (const char *ptr = buffer; ptr < buffer + length && !stopped;) {
                        const auto *event = reinterpret_cast<const inotify_event *>(ptr);
                        ptr += sizeof(inotify_event) + event->len;
                        if (event->mask & IN_Q_OVERFLOW) {
                            rescan();
                            rebuild = true;
                            continue;
                        }
                        const auto found = watches.find(event->wd);
                        if (found == watches.end()) {
                            continue;
                        }
                        const auto parent = found->second;
                        if (event->mask & IN_IGNORED) {
                            watched.erase(parent);
                            watches.erase(found);
                            continue;
                        }
                        if (event->mask & (IN_DELETE_SELF | IN_MOVE_SELF)) {
                            if (parent.empty()) {
                                rescan();
                                rebuild = true;
                            }
                            continue;
                        }
                        if (!event->len) {
                            continue;
                        }
                        const auto path = parent.empty() ? std::string{event->name} : parent + "/" + event->name;
                        const bool directory = event->mask & IN_ISDIR;
                        uint32 kinds{0};
                        if (event->mask & IN_CREATE) {
                            kinds |= ADDED;
                        }
                        if (event->mask & IN_DELETE) {
                            kinds |= REMOVED;
                        }
                        if (event->mask & IN_MOVED_FROM) {
                            kinds |= REMOVED | RENAMED;
                        }
                        if (event->mask & IN_MOVED_TO) {
                            kinds |= ADDED | RENAMED;
                        }
                        if (event->mask & (IN_MODIFY | IN_CLOSE_WRITE | IN_ATTRIB)) {
                            kinds |= MODIFIED;
                        }
                        record(path, kinds, directory);
                        if (directory && options.recursive && (kinds & REMOVED)) {
                            for (auto it = watches.begin(); it != watches.end();) {
                                if (it->second == path || it->second.starts_with(path + "/")) {
                                    inotify_rm_watch(fd, it->first);
                                    watched.erase(it->second);
                                    it = watches.erase(it);
                                } else {
                                    ++it;
                                }
                            }
                        }
                        if (directory && options.recursive && (kinds & ADDED) && !isIgnored(path, true)) {
                            addTree(path);
                        }
                    }
                }
            }
        } catch (const std::exception &error) {
            Log::warning("DirectoryWatcher: ", error.what());
            rescan();
        }
        if (fd != -1) {
            ::close(fd);
        }
    }
}
