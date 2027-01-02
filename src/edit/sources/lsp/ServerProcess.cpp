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
#else
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <pthread.h>
#include <sys/wait.h>
#include <unistd.h>
#endif
module etabli.edit.sources.lsp_process;

import std;

namespace etabli::edit {

    namespace {
        std::string resolveProgram(const std::string &program) {
            const auto path = std::filesystem::path{std::u8string{program.begin(), program.end()}};
            if (path.is_absolute() || !path.has_parent_path()) {
                return program;
            }
            auto error = std::error_code{};
            const auto absolute = std::filesystem::absolute(path, error);
            if (error) {
                return program;
            }
            const auto utf8 = absolute.lexically_normal().u8string();
            return {utf8.begin(), utf8.end()};
        }
    }

    ServerProcess::~ServerProcess() {
        terminate();
        closeInput();
        closeOutput();
    }

#ifdef _WIN32

    namespace {
        std::string quoteArgument(const std::string &argument) {
            if (!argument.empty() && argument.find_first_of(" \t\"") == std::string::npos) {
                return argument;
            }
            auto quoted = std::string{"\""};
            auto backslashes = 0;
            for (const auto c : argument) {
                if (c == '\\') {
                    backslashes++;
                } else if (c == '"') {
                    quoted.append(backslashes * 2 + 1, '\\');
                    backslashes = 0;
                } else {
                    quoted.append(backslashes, '\\');
                    backslashes = 0;
                }
                if (c != '\\') {
                    quoted += c;
                }
            }
            quoted.append(backslashes * 2, '\\');
            return quoted + "\"";
        }
    }

    bool ServerProcess::start(const std::vector<std::string> &command,
                              const std::filesystem::path &workingDirectory) {
        if (running || command.empty()) {
            return false;
        }

        auto attributes = SECURITY_ATTRIBUTES{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
        HANDLE childInputRead{nullptr}, parentInputWrite{nullptr};
        HANDLE parentOutputRead{nullptr}, childOutputWrite{nullptr};
        if (!CreatePipe(&childInputRead, &parentInputWrite, &attributes, 0)) {
            return false;
        }
        if (!CreatePipe(&parentOutputRead, &childOutputWrite, &attributes, 0)) {
            CloseHandle(childInputRead);
            CloseHandle(parentInputWrite);
            return false;
        }
        if (!SetHandleInformation(parentInputWrite, HANDLE_FLAG_INHERIT, 0) ||
            !SetHandleInformation(parentOutputRead, HANDLE_FLAG_INHERIT, 0)) {
            CloseHandle(childInputRead);
            CloseHandle(parentInputWrite);
            CloseHandle(parentOutputRead);
            CloseHandle(childOutputWrite);
            return false;
        }

        auto commandLine = quoteArgument(resolveProgram(command.front()));
        for (const auto &argument : command | std::views::drop(1)) {
            commandLine += ' ';
            commandLine += quoteArgument(argument);
        }

        const auto utf8Length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, commandLine.c_str(), -1, nullptr, 0);
        auto wideCommand = std::wstring(static_cast<std::size_t>(utf8Length), L'\0');
        auto job = CreateJobObjectW(nullptr, nullptr);
        auto limits = JOBOBJECT_EXTENDED_LIMIT_INFORMATION{};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (!utf8Length || !job ||
            !SetInformationJobObject(job, JobObjectExtendedLimitInformation, &limits, sizeof(limits))) {
            if (job) {
                CloseHandle(job);
            }
            CloseHandle(childInputRead);
            CloseHandle(parentInputWrite);
            CloseHandle(parentOutputRead);
            CloseHandle(childOutputWrite);
            return false;
        }
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, commandLine.c_str(), -1, wideCommand.data(), utf8Length);
        auto startupInfo = STARTUPINFOW{};
        startupInfo.cb = sizeof(startupInfo);
        startupInfo.dwFlags = STARTF_USESTDHANDLES;
        startupInfo.hStdInput = childInputRead;
        startupInfo.hStdOutput = childOutputWrite;
        startupInfo.hStdError = CreateFileW(L"NUL",
                                            GENERIC_WRITE,
                                            FILE_SHARE_READ | FILE_SHARE_WRITE,
                                            &attributes,
                                            OPEN_EXISTING,
                                            FILE_ATTRIBUTE_NORMAL,
                                            nullptr);
        auto processInfo = PROCESS_INFORMATION{};
        const auto created = startupInfo.hStdError != INVALID_HANDLE_VALUE &&
                             CreateProcessW(nullptr,
                                            wideCommand.data(),
                                            nullptr,
                                            nullptr,
                                            TRUE,
                                            CREATE_NO_WINDOW | CREATE_SUSPENDED,
                                            nullptr,
                                            workingDirectory.empty() ? nullptr : workingDirectory.c_str(),
                                            &startupInfo,
                                            &processInfo);
        CloseHandle(childInputRead);
        CloseHandle(childOutputWrite);
        if (startupInfo.hStdError != INVALID_HANDLE_VALUE) {
            CloseHandle(startupInfo.hStdError);
        }
        if (!created) {
            CloseHandle(job);
            CloseHandle(parentInputWrite);
            CloseHandle(parentOutputRead);
            return false;
        }
        if (!AssignProcessToJobObject(job, processInfo.hProcess) || ResumeThread(processInfo.hThread) == DWORD(-1)) {
            TerminateProcess(processInfo.hProcess, 1);
            CloseHandle(processInfo.hThread);
            CloseHandle(processInfo.hProcess);
            CloseHandle(job);
            CloseHandle(parentInputWrite);
            CloseHandle(parentOutputRead);
            return false;
        }
        CloseHandle(processInfo.hThread);
        jobHandle = job;
        processHandle = processInfo.hProcess;
        inputHandle = parentInputWrite;
        outputHandle = parentOutputRead;
        running = true;
        return true;
    }

    std::int64_t ServerProcess::read(char *buffer,
                                     const std::size_t maxSize) const {
        if (outputHandle == nullptr) {
            return -1;
        }
        auto count = DWORD{0};
        if (!ReadFile(outputHandle, buffer, static_cast<DWORD>(maxSize), &count, nullptr)) {
            return GetLastError() == ERROR_BROKEN_PIPE ? 0 : -1;
        }
        return count;
    }

    bool ServerProcess::write(const char *buffer,
                              const std::size_t size) const {
        if (inputHandle == nullptr) {
            return false;
        }
        auto written = std::size_t{0};
        while (written < size) {
            auto count = DWORD{0};
            if (!WriteFile(inputHandle, buffer + written, static_cast<DWORD>(size - written), &count, nullptr) ||
                (count == 0)) {
                return false;
            }
            written += count;
        }
        return true;
    }

    void ServerProcess::closeInput() {
        if (inputHandle != nullptr) {
            CloseHandle(inputHandle);
            inputHandle = nullptr;
        }
    }

    void ServerProcess::terminate() {
        if (processHandle != nullptr) {
            const auto status = WaitForSingleObject(processHandle, EXIT_TIMEOUT_MS);
            if (status != WAIT_OBJECT_0) {
                TerminateJobObject(jobHandle, 1);
            }
            CloseHandle(jobHandle);
            jobHandle = nullptr;
            CloseHandle(processHandle);
            processHandle = nullptr;
        }
        running = false;
    }

    void ServerProcess::closeOutput() {
        if (outputHandle != nullptr) {
            CloseHandle(outputHandle);
            outputHandle = nullptr;
        }
    }

#else

    bool ServerProcess::start(const std::vector<std::string> &command,
                              const std::filesystem::path &workingDirectory) {
        if (running || command.empty()) {
            return false;
        }

        int inputPipe[2];
        int outputPipe[2];
        if (pipe2(inputPipe, O_CLOEXEC) == -1) {
            return false;
        }
        if (pipe2(outputPipe, O_CLOEXEC) == -1) {
            close(inputPipe[0]);
            close(inputPipe[1]);
            return false;
        }

        const auto program = resolveProgram(command.front());
        auto arguments = std::vector<char *>{};
        arguments.reserve(command.size() + 1);
        arguments.push_back(const_cast<char *>(program.c_str()));
        for (const auto &argument : command | std::views::drop(1)) {
            arguments.push_back(const_cast<char *>(argument.c_str()));
        }
        arguments.push_back(nullptr);

        const auto childPid = fork();
        if (childPid == -1) {
            close(inputPipe[0]);
            close(inputPipe[1]);
            close(outputPipe[0]);
            close(outputPipe[1]);
            return false;
        }
        if (childPid == 0) {
            setpgid(0, 0);
            dup2(inputPipe[0], STDIN_FILENO);
            dup2(outputPipe[1], STDOUT_FILENO);
            close(inputPipe[0]);
            close(inputPipe[1]);
            close(outputPipe[0]);
            close(outputPipe[1]);
            if (!workingDirectory.empty() && (chdir(workingDirectory.c_str()) != 0)) {
                _exit(127);
            }
            execvp(arguments[0], arguments.data());
            _exit(127);
        }

        setpgid(childPid, childPid);
        close(inputPipe[0]);
        close(outputPipe[1]);
        pid = childPid;
        inputFd = inputPipe[1];
        outputFd = outputPipe[0];
        running = true;
        return true;
    }

    std::int64_t ServerProcess::read(char *buffer,
                                     const std::size_t maxSize) const {
        if (outputFd == -1) {
            return -1;
        }
        while (true) {
            const auto count = ::read(outputFd, buffer, maxSize);
            if ((count == -1) && (errno == EINTR)) {
                continue;
            }
            return count;
        }
    }

    bool ServerProcess::write(const char *buffer,
                              const std::size_t size) const {
        if (inputFd == -1) {
            return false;
        }
        auto blocked = sigset_t{};
        sigemptyset(&blocked);
        sigaddset(&blocked, SIGPIPE);
        auto previous = sigset_t{};
        pthread_sigmask(SIG_BLOCK, &blocked, &previous);

        auto written = std::size_t{0};
        auto done = true;
        while (written < size) {
            const auto count = ::write(inputFd, buffer + written, size - written);
            if (count == -1) {
                if (errno == EINTR) {
                    continue;
                }
                done = false;
                break;
            }
            written += static_cast<std::size_t>(count);
        }

        if (!done && (sigismember(&previous, SIGPIPE) == 0)) {
            auto pending = sigset_t{};
            sigpending(&pending);
            if (sigismember(&pending, SIGPIPE) == 1) {
                auto raised = 0;
                sigwait(&blocked, &raised);
            }
        }
        pthread_sigmask(SIG_SETMASK, &previous, nullptr);
        return done;
    }

    void ServerProcess::closeInput() {
        if (inputFd != -1) {
            close(inputFd);
            inputFd = -1;
        }
    }

    void ServerProcess::terminate() {
        if (pid != -1) {
            siginfo_t status{};
            for (auto attempt = 0; attempt < EXIT_ATTEMPTS; ++attempt) {
                if (waitid(P_PID, static_cast<id_t>(pid), &status, WEXITED | WNOHANG | WNOWAIT) == 0 &&
                    status.si_pid != 0) {
                    break;
                }
                std::this_thread::sleep_for(EXIT_DELAY);
            }
            kill(-pid, SIGKILL);
            if (status.si_pid == 0) {
                kill(pid, SIGKILL);
            }
            while (waitpid(pid, nullptr, 0) == -1 && errno == EINTR) {
            }
            pid = -1;
        }
        running = false;
    }

    void ServerProcess::closeOutput() {
        if (outputFd != -1) {
            close(outputFd);
            outputFd = -1;
        }
    }

#endif

}
