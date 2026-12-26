module;
#include <CoreServices/CoreServices.h>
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
        start();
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
        if (const auto loop = runLoop.load()) {
            CFRunLoopStop(loop);
            CFRunLoopWakeUp(loop);
        }
        if (worker.joinable()) {
            worker.join();
        }
        if (const auto loop = runLoop.exchange(nullptr)) {
            CFRelease(loop);
        }
    }

    void DirectoryWatcher::run() {
        const auto loop = CFRunLoopGetCurrent();
        CFRetain(loop);
        runLoop.store(loop);
        bool hadRoot{false};
        while (!stopped) {
            std::error_code error;
            if (!std::filesystem::is_directory(directoryPath, error)) {
                if (hadRoot) {
                    rescan();
                    hadRoot = false;
                }
                CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.25, false);
                // A loop without sources may return immediately.
                std::this_thread::sleep_for(std::chrono::milliseconds{100});
                continue;
            }
            const auto path = CFStringCreateWithCString(
                kCFAllocatorDefault,
                directoryPath.c_str(),
                kCFStringEncodingUTF8);
            if (!path) {
                rescan();
                break;
            }
            const void *values[]{path};
            const auto paths = CFArrayCreate(kCFAllocatorDefault, values, 1, &kCFTypeArrayCallBacks);
            CFRelease(path);
            if (!paths) {
                rescan();
                break;
            }
            FSEventStreamContext context{0, this, nullptr, nullptr, nullptr};
            const auto stream = FSEventStreamCreate(
                kCFAllocatorDefault,
                &onDirectoryChanged,
                &context,
                paths,
                kFSEventStreamEventIdSinceNow,
                0.05,
                kFSEventStreamCreateFlagFileEvents | kFSEventStreamCreateFlagNoDefer |
                    kFSEventStreamCreateFlagWatchRoot);
            CFRelease(paths);
            if (!stream) {
                rescan();
                break;
            }
            FSEventStreamScheduleWithRunLoop(stream, loop, kCFRunLoopDefaultMode);
            if (!FSEventStreamStart(stream)) {
                Log::warning("DirectoryWatcher: FSEventStreamStart failed for ", directoryPath);
                FSEventStreamInvalidate(stream);
                FSEventStreamRelease(stream);
                rescan();
                break;
            }
            if (!hadRoot || restartStream) {
                rescan();
                hadRoot = true;
            }
            restartStream = false;
            while (!stopped && !restartStream && std::filesystem::is_directory(directoryPath, error) && !error) {
                CFRunLoopRunInMode(kCFRunLoopDefaultMode, 0.25, false);
            }
            FSEventStreamStop(stream);
            FSEventStreamUnscheduleFromRunLoop(stream, loop, kCFRunLoopDefaultMode);
            FSEventStreamInvalidate(stream);
            FSEventStreamRelease(stream);
        }
    }

    void DirectoryWatcher::onDirectoryChanged(
        ConstFSEventStreamRef,
        void *info,
        const size_t count,
        void *paths,
        const FSEventStreamEventFlags flags[],
        const FSEventStreamEventId[]) {
        const auto self = static_cast<DirectoryWatcher *>(info);
        const auto names = static_cast<const char *const *>(paths);
        for (size_t i = 0; i < count; ++i) {
            if (flags[i] & kFSEventStreamEventFlagRootChanged) {
                self->restartStream = true;
            }
            if (flags[i] & (kFSEventStreamEventFlagMustScanSubDirs | kFSEventStreamEventFlagUserDropped |
                            kFSEventStreamEventFlagKernelDropped | kFSEventStreamEventFlagRootChanged)) {
                self->rescan();
            }
            const auto path = std::filesystem::path{names[i]}.lexically_relative(self->directoryPath).generic_string();
            if (path.empty() || path == "." || path.starts_with("../")) {
                continue;
            }
            if (!self->options.recursive && path.find('/') != std::string::npos) {
                continue;
            }
            uint32 kinds{0};
            if (flags[i] & kFSEventStreamEventFlagItemCreated) {
                kinds |= ADDED;
            }
            if (flags[i] & kFSEventStreamEventFlagItemRemoved) {
                kinds |= REMOVED;
            }
            if (flags[i] & (kFSEventStreamEventFlagItemModified | kFSEventStreamEventFlagItemInodeMetaMod)) {
                kinds |= MODIFIED;
            }
            if (flags[i] & kFSEventStreamEventFlagItemRenamed) {
                kinds |= RENAMED;
            }
            if (kinds) {
                self->record(path, kinds, flags[i] & kFSEventStreamEventFlagItemIsDir);
            }
        }
    }
}
