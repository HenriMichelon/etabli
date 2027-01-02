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
#ifdef _WIN32
#include <windows.h>
#endif
export module etabli.directory_watcher;

import std;
import etabli.ignore_rules;
import etabli.types;

export namespace etabli {

    /**
     * %A directory monitor
     */
    class DirectoryWatcher {
    public:
        enum ChangeKind : uint32 { ADDED = 1, REMOVED = 2, MODIFIED = 4, RENAMED = 8 };

        struct Change {
            std::string path; //!< Root-relative path using '/' (no trailing slash).
            uint32 kinds{0};
            bool directory{false};
        };

        struct Batch {
            std::string root; //!< Absolute physical root
            std::vector<Change> changes;
            bool rescan{false};
            std::size_t generation{0};
        };

        struct Options {
            bool recursive{true};
            uint32 debounceMs{100};
            std::vector<std::string> ignoredPaths;
            std::vector<std::string> alwaysInclude;
        };

        /** Start monitoring a directory */
        DirectoryWatcher(
            const std::filesystem::path &root,
            Options options);

        ~DirectoryWatcher();

        DirectoryWatcher(const DirectoryWatcher &) = delete;
        DirectoryWatcher &operator=(const DirectoryWatcher &) = delete;

        /** Replace exclusions */
        void setIgnoredPaths(const std::vector<std::string> &lines);

        std::optional<Batch> takeChanges();

        /** Starts the worker */
        void start();

        /** Wake, join, and release native resources */
        void stop() noexcept;

    private:
        const Options options;
        const std::string directoryPath;
        std::thread worker;
        std::atomic_bool stopped{false};
        mutable std::mutex mutex;
        IgnoreRules ignores;
        std::size_t generation{0};
        std::map<std::string, Change> pending;
        bool needsRescan{false};
        std::chrono::steady_clock::time_point firstChange{}, lastChange{};

#ifdef _WIN32
        static constexpr DWORD filter = FILE_NOTIFY_CHANGE_LAST_WRITE | FILE_NOTIFY_CHANGE_SIZE |
                                        FILE_NOTIFY_CHANGE_FILE_NAME | FILE_NOTIFY_CHANGE_DIR_NAME;
        HANDLE stopEvent{nullptr};
#else
        int pipeFd[2]{-1, -1};
        std::atomic_size_t installedGeneration{0};
#endif

        bool isIgnored(
            const std::string &path,
            bool directory) const;

        bool isIgnoredLocked(
            const std::string &path,
            bool directory) const;

        std::size_t configurationGeneration() const;

        void record(
            const std::string &path,
            uint32 kinds,
            bool directory);

        void rescan();

        void run();

        bool configurationReady() const;
    };
}
