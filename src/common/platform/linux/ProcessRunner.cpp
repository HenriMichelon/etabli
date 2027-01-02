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
#include <fcntl.h>
#include <signal.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <sys/wait.h>
#include <unistd.h>
module etabli.process_runner;

import std;
import etabli.process_options;

namespace {

    std::vector<std::string> tokenizeCommand(const std::string &command) {
        auto args = std::vector<std::string>{};
        auto current = std::string{};
        auto inQuotes = false;
        auto hasCurrent = false;

        for (std::size_t i = 0; i < command.size(); ++i) {
            const auto c = command[i];
            if (inQuotes) {
                if (c == '\\' && i + 1 < command.size() && (command[i + 1] == '"' || command[i + 1] == '\\')) {
                    current += command[++i];
                } else if (c == '"') {
                    inQuotes = false;
                } else {
                    current += c;
                }
            } else if (c == '"') {
                inQuotes = true;
                hasCurrent = true;
            } else if (std::isspace(static_cast<unsigned char>(c))) {
                if (hasCurrent) {
                    args.push_back(std::move(current));
                    current.clear();
                    hasCurrent = false;
                }
            } else {
                current += c;
                hasCurrent = true;
            }
        }
        if (hasCurrent) {
            args.push_back(std::move(current));
        }
        return args;
    }

    int exitCodeFromStatus(const int status) {
        if (WIFEXITED(status)) {
            return WEXITSTATUS(status);
        }
        if (WIFSIGNALED(status)) {
            return -WTERMSIG(status);
        }
        return -1;
    }

}

namespace etabli {

    ProcessRunner::ProcessRunner(
        const std::string &command,
        const std::filesystem::path &workingDirectory,
        LineCallback onLine,
        ExitCallback onExit,
        bool pipeInput,
        std::function<void(std::string_view)> onStdoutChunk,
        ProcessEnvironment environment)
        : onLine{std::move(onLine)},
          onExit{std::move(onExit)},
          onStdoutChunk{std::move(onStdoutChunk)},
          command{command},
          workingDirectory{workingDirectory},
          pipeInput{pipeInput},
          environment{std::move(environment)} {
        try {
            start();
        } catch (...) {
            stop();
            if (stdoutFd != -1) {
                close(stdoutFd);
            }
            if (stderrFd != -1) {
                close(stderrFd);
            }
            if (pid > 0) {
                int status{};
                while (waitpid(pid, &status, 0) == -1 && errno == EINTR) {
                }
            }
            throw;
        }
    }

    ProcessRunner::~ProcessRunner() { stop(); }

    bool ProcessRunner::isRunning() const { return running.load(); }

    void ProcessRunner::start() {
        auto args = tokenizeCommand(command);
        if (args.empty()) {
            throw std::runtime_error("ProcessRunner: empty command");
        }

        if (!environment.empty()) {
            auto prefix = std::vector<std::string>{"env", "--"};
            for (const auto &[name, value] : environment) {
                prefix.push_back(name + "=" + value);
            }
            args.insert(args.begin(), prefix.begin(), prefix.end());
        }

        auto argv = std::vector<char *>{};
        argv.reserve(args.size() + 1);
        for (const auto &arg : args) {
            argv.push_back(const_cast<char *>(arg.c_str()));
        }
        argv.push_back(nullptr);

        int stdoutPipe[2];
        int stderrPipe[2];
        int wakeupPipe[2];
        if (pipe2(stdoutPipe, O_CLOEXEC) == -1) {
            throw std::runtime_error("ProcessRunner: pipe2 failed for stdout");
        }
        if (pipe2(stderrPipe, O_CLOEXEC) == -1) {
            close(stdoutPipe[0]);
            close(stdoutPipe[1]);
            throw std::runtime_error("ProcessRunner: pipe2 failed for stderr");
        }
        if (pipe2(wakeupPipe, O_CLOEXEC | O_NONBLOCK) == -1) {
            close(stdoutPipe[0]);
            close(stdoutPipe[1]);
            close(stderrPipe[0]);
            close(stderrPipe[1]);
            throw std::runtime_error("ProcessRunner: pipe2 failed for the wakeup pipe");
        }

        const auto closePipes = [&] {
            for (const auto fd :
                 {stdoutPipe[0], stdoutPipe[1], stderrPipe[0], stderrPipe[1], wakeupPipe[0], wakeupPipe[1]}) {
                close(fd);
            }
        };
        int inputSockets[2]{-1, -1};
        if (pipeInput && socketpair(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0, inputSockets) == -1) {
            closePipes();
            throw std::runtime_error("ProcessRunner: failed to create stdin socket");
        }

        const auto childPid = fork();
        if (childPid == -1) {
            closePipes();
            if (pipeInput) {
                close(inputSockets[0]);
                close(inputSockets[1]);
            }
            throw std::runtime_error(std::string{"ProcessRunner: fork failed for command: "} + command);
        }

        if (childPid == 0) {
            setpgid(0, 0);
            dup2(stdoutPipe[1], STDOUT_FILENO);
            dup2(stderrPipe[1], STDERR_FILENO);
            closePipes();
            if (pipeInput) {
                if (dup2(inputSockets[1], STDIN_FILENO) == -1) {
                    _exit(127);
                }
                close(inputSockets[0]);
                close(inputSockets[1]);
            }

            if (chdir(workingDirectory.c_str()) != 0) {
                _exit(127);
            }
            execvp(argv[0], argv.data());
            _exit(127);
        }

        setpgid(childPid, childPid);
        close(stdoutPipe[1]);
        close(stderrPipe[1]);
        if (pipeInput) {
            close(inputSockets[1]);
            stdinFd = inputSockets[0];
        }
        pid = childPid;
        stdoutFd = stdoutPipe[0];
        stderrFd = stderrPipe[0];
        wakeupReadFd = wakeupPipe[0];
        wakeupFd = wakeupPipe[1];

        running = true;
        worker = std::thread([this] { run(); });
    }

    void ProcessRunner::run() {
        auto stdoutBuffer = std::string{};
        auto stderrBuffer = std::string{};
        auto stdoutOpen = true;
        auto stderrOpen = true;

        const auto dispatchLines = [](std::string &buffer, const ProcessStreamType type, const LineCallback &cb) {
            std::size_t pos;
            while ((pos = buffer.find('\n')) != std::string::npos) {
                auto line = buffer.substr(0, pos);
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                buffer.erase(0, pos + 1);
                if (cb) {
                    cb(type, line);
                }
            }
        };

        auto readAvailable = [&](const int &fd, std::string &buffer, const ProcessStreamType type, bool &open) {
            char chunk[4096];
            const auto len = ::read(fd, chunk, sizeof(chunk));
            if (len > 0) {
                if (type == ProcessStreamType::STDOUT && onStdoutChunk) {
                    onStdoutChunk({chunk, static_cast<std::size_t>(len)});
                    return;
                }
                buffer.append(chunk, static_cast<std::size_t>(len));
                dispatchLines(buffer, type, onLine);
            } else {
                open = false;
            }
        };

        auto terminateRequested = false;
        auto killed = false;
        auto deadline = std::chrono::steady_clock::time_point{};
        auto abandoned = false;
        while ((stdoutOpen || stderrOpen) && !abandoned) {
            fd_set readFds;
            FD_ZERO(&readFds);
            auto maxFd = wakeupReadFd;
            FD_SET(wakeupReadFd, &readFds);
            if (stdoutOpen) {
                FD_SET(stdoutFd, &readFds);
                maxFd = std::max(maxFd, stdoutFd);
            }
            if (stderrOpen) {
                FD_SET(stderrFd, &readFds);
                maxFd = std::max(maxFd, stderrFd);
            }

            auto timeout = timeval{};
            auto *timeoutPtr = static_cast<timeval *>(nullptr);
            if (terminateRequested) {
                const auto remaining = std::chrono::duration_cast<std::chrono::microseconds>(
                                           deadline - std::chrono::steady_clock::now())
                                           .count();
                const auto microseconds = std::max<std::int64_t>(0, remaining);
                timeout.tv_sec = microseconds / 1'000'000;
                timeout.tv_usec = microseconds % 1'000'000;
                timeoutPtr = &timeout;
            }

            const auto ret = select(maxFd + 1, &readFds, nullptr, nullptr, timeoutPtr);
            if (ret < 0) {
                if (errno == EINTR) {
                    continue;
                }
                break;
            }
            if (ret == 0) {
                if (killed) {
                    abandoned = true;
                } else {
                    killed = true;
                    if (pid > 0) {
                        kill(-pid, SIGKILL);
                    }
                    deadline = std::chrono::steady_clock::now() + KILL_TIMEOUT;
                }
                continue;
            }

            if (FD_ISSET(wakeupReadFd, &readFds)) {
                char discard[64];
                while (read(wakeupReadFd, discard, sizeof(discard)) > 0) {
                }
                if (!terminateRequested) {
                    terminateRequested = true;
                    deadline = std::chrono::steady_clock::now() + TERMINATE_TIMEOUT;
                }
            }
            if (stdoutOpen && FD_ISSET(stdoutFd, &readFds)) {
                readAvailable(stdoutFd, stdoutBuffer, ProcessStreamType::STDOUT, stdoutOpen);
            }
            if (stderrOpen && FD_ISSET(stderrFd, &readFds)) {
                readAvailable(stderrFd, stderrBuffer, ProcessStreamType::STDERR, stderrOpen);
            }
        }

        if (!stdoutBuffer.empty() && onLine) {
            onLine(ProcessStreamType::STDOUT, stdoutBuffer);
        }
        if (!stderrBuffer.empty() && onLine) {
            onLine(ProcessStreamType::STDERR, stderrBuffer);
        }

        auto status = 0;
        auto exitCode = -1;
        if (pid > 0 && waitpid(pid, &status, 0) == pid) {
            exitCode = exitCodeFromStatus(status);
        }
        pid = -1;

        close(stdoutFd);
        stdoutFd = -1;
        close(stderrFd);
        stderrFd = -1;

        running = false;
        if (onExit) {
            onExit(exitCode);
        }
    }

    void ProcessRunner::terminate() const {
        if (pid <= 0) {
            return;
        }
        kill(-pid, SIGTERM);
        if (wakeupFd != -1) {
            constexpr char byte = 1;
            write(wakeupFd, &byte, 1);
        }
    }

    bool ProcessRunner::writeInput(std::string_view input) const {
        if (stdinFd == -1 || !running) {
            return false;
        }
        while (!input.empty()) {
            const auto sent = send(stdinFd, input.data(), input.size(), MSG_DONTWAIT | MSG_NOSIGNAL);
            if (sent == -1 && errno == EINTR) {
                continue;
            }
            if (sent <= 0) {
                return false;
            }
            input.remove_prefix(static_cast<std::size_t>(sent));
        }
        return true;
    }

    void ProcessRunner::stop() noexcept {
        if (pid > 0) {
            kill(-pid, SIGKILL);
        }
        terminate();
        if (worker.joinable()) {
            worker.join();
        }
        if (stdinFd != -1) {
            close(stdinFd);
            stdinFd = -1;
        }
        if (wakeupFd != -1) {
            close(wakeupFd);
            wakeupFd = -1;
        }
        if (wakeupReadFd != -1) {
            close(wakeupReadFd);
            wakeupReadFd = -1;
        }
    }

}
