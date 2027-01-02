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

export module etabli.process_runner;

import std;
import etabli.process_options;
import etabli.types;

export namespace etabli {

    enum class ProcessStreamType { STDOUT, STDERR };

    /**
     * Launches an external process asynchronously and streams its output line by line.
     */
    class ProcessRunner {
    public:
        using LineCallback = std::function<void(ProcessStreamType, const std::string &line)>;
        using ExitCallback = std::function<void(int exitCode)>;

        static constexpr auto TERMINATE_TIMEOUT{std::chrono::seconds{5}};
        static constexpr auto KILL_TIMEOUT{std::chrono::seconds{1}};

        ProcessRunner(
            const std::string &command,
            const std::filesystem::path &workingDirectory,
            LineCallback onLine,
            ExitCallback onExit,
            bool pipeInput = false,
            std::function<void(std::string_view)> onStdoutChunk = {},
            ProcessEnvironment environment = {});

        ProcessRunner(
            const std::vector<std::string> &arguments,
            const std::filesystem::path &workingDirectory,
            LineCallback onLine,
            ExitCallback onExit,
            bool pipeInput = false,
            std::function<void(std::string_view)> onStdoutChunk = {},
            ProcessEnvironment environment = {})
            : ProcessRunner{
                  processCommandLine(arguments),
                  workingDirectory,
                  std::move(onLine),
                  std::move(onExit),
                  pipeInput,
                  std::move(onStdoutChunk),
                  std::move(environment)} {}

        ~ProcessRunner();

        bool isRunning() const;

        void terminate() const;
        bool writeInput(std::string_view input) const;

        ProcessRunner(const ProcessRunner &) = delete;
        ProcessRunner &operator=(const ProcessRunner &) = delete;

    private:
        std::thread worker;
        std::atomic<bool> running{false};
        LineCallback onLine;
        ExitCallback onExit;
        std::function<void(std::string_view)> onStdoutChunk;

        std::string command;
        std::filesystem::path workingDirectory;
        bool pipeInput;
        ProcessEnvironment environment;

#ifdef _WIN32
        void *processHandle{nullptr};
        void *jobHandle{nullptr};
        void *stdinHandle{nullptr};
        void *stdoutHandle{nullptr};
        void *stderrHandle{nullptr};
        void *stopEvent{nullptr};
#elif defined(__linux__)
        std::atomic<int> pid{-1};
        int stdinFd{-1};
        int stdoutFd{-1};
        int stderrFd{-1};
        int wakeupFd{-1};
        int wakeupReadFd{-1};
#endif

        void start();
        void run();
        void stop() noexcept;
    };

}
