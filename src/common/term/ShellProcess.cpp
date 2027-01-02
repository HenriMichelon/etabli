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
#ifndef NTDDI_VERSION
#define NTDDI_VERSION 0x0A000006
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <stdlib.h>
#include <windows.h>
#ifndef PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE
#define PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE ProcThreadAttributeValue(22, FALSE, TRUE, FALSE)
#endif
#else
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
#endif
module etabli.term.shell;

import std;
import etabli.process_options;

namespace etabli {

    ShellProcess::~ShellProcess() { terminate(); }

    void ShellProcess::interruptRead() { readInterrupted = true; }

#ifdef _WIN32

    ShellProcess::Command ShellProcess::defaultShell() {
        auto path = std::vector<wchar_t>(32768);
        for (const auto *executable : {L"pwsh.exe", L"powershell.exe"}) {
            const auto length = SearchPathW(
                nullptr,
                executable,
                nullptr,
                static_cast<DWORD>(path.size()),
                path.data(),
                nullptr);
            if (length > 0 && length < path.size()) {
                return {std::wstring{path.data(), length}, L"-NoLogo"};
            }
        }

        const auto length = GetSystemDirectoryW(path.data(), static_cast<UINT>(path.size()));
        if (length > 0 && length < path.size()) {
            const auto executable = std::wstring{path.data(), length} + L"\\WindowsPowerShell\\v1.0\\powershell.exe";
            const auto attributes = GetFileAttributesW(executable.c_str());
            if (attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY)) {
                return {executable, L"-NoLogo"};
            }
        }
        const auto *comspec = _wgetenv(L"COMSPEC");
        return {comspec == nullptr || *comspec == L'\0' ? L"cmd.exe" : comspec};
    }

    std::wstring ShellProcess::quoteArgument(const std::wstring &argument) {
        if (!argument.empty() && argument.find_first_of(L" \t\"") == std::wstring::npos) {
            return argument;
        }
        auto quoted = std::wstring{L"\""};
        auto backslashes = 0;
        for (const auto c : argument) {
            if (c == L'\\') {
                backslashes++;
            } else if (c == L'"') {
                quoted.append(backslashes * 2 + 1, L'\\');
                backslashes = 0;
            } else {
                quoted.append(backslashes, L'\\');
                backslashes = 0;
            }
            if (c != L'\\') {
                quoted += c;
            }
        }
        quoted.append(backslashes * 2, L'\\');
        return quoted + L"\"";
    }

    bool ShellProcess::start(
        const Command &command,
        const std::filesystem::path &workingDirectory,
        const std::uint32_t columns,
        const std::uint32_t rows,
        const ProcessEnvironment &overrides) {
        auto environment = windowsEnvironmentBlock(overrides);
        if (running || command.empty()) {
            return false;
        }

        HANDLE consoleInputRead{nullptr}, consoleInputWrite{nullptr};
        HANDLE consoleOutputRead{nullptr}, consoleOutputWrite{nullptr};
        if (!CreatePipe(&consoleInputRead, &consoleInputWrite, nullptr, 0)) {
            return false;
        }
        if (!CreatePipe(&consoleOutputRead, &consoleOutputWrite, nullptr, 0)) {
            CloseHandle(consoleInputRead);
            CloseHandle(consoleInputWrite);
            return false;
        }

        auto size = COORD{
            static_cast<SHORT>(std::max(std::uint32_t{1}, columns)),
            static_cast<SHORT>(std::max(std::uint32_t{1}, rows))};
        HPCON console{nullptr};
        const auto created = CreatePseudoConsole(size, consoleInputRead, consoleOutputWrite, 0, &console);
        CloseHandle(consoleInputRead);
        CloseHandle(consoleOutputWrite);
        if (FAILED(created)) {
            CloseHandle(consoleInputWrite);
            CloseHandle(consoleOutputRead);
            return false;
        }

        auto attributesSize = SIZE_T{0};
        InitializeProcThreadAttributeList(nullptr, 1, 0, &attributesSize);
        auto attributes = std::vector<char>(attributesSize);
        auto *attributeList = reinterpret_cast<LPPROC_THREAD_ATTRIBUTE_LIST>(attributes.data());
        const auto initialized = InitializeProcThreadAttributeList(attributeList, 1, 0, &attributesSize);
        if (!initialized || !UpdateProcThreadAttribute(
                                attributeList,
                                0,
                                PROC_THREAD_ATTRIBUTE_PSEUDOCONSOLE,
                                console,
                                sizeof(console),
                                nullptr,
                                nullptr)) {
            if (initialized) {
                DeleteProcThreadAttributeList(attributeList);
            }
            CloseHandle(consoleInputWrite);
            CloseHandle(consoleOutputRead);
            ClosePseudoConsole(console);
            return false;
        }

        auto commandLine = quoteArgument(command.front());
        for (const auto &argument : command | std::views::drop(1)) {
            commandLine += L' ';
            commandLine += quoteArgument(argument);
        }

        auto startupInfo = STARTUPINFOEXW{};
        startupInfo.StartupInfo.cb = sizeof(startupInfo);
        startupInfo.lpAttributeList = attributeList;
        auto processInfo = PROCESS_INFORMATION{};
        const auto directory = workingDirectory.native();
        const auto started = CreateProcessW(
            nullptr,
            commandLine.data(),
            nullptr,
            nullptr,
            FALSE,
            EXTENDED_STARTUPINFO_PRESENT | CREATE_UNICODE_ENVIRONMENT,
            environment.empty() ? nullptr : environment.data(),
            directory.empty() ? nullptr : directory.c_str(),
            &startupInfo.StartupInfo,
            &processInfo);
        DeleteProcThreadAttributeList(attributeList);
        if (!started) {
            CloseHandle(consoleInputWrite);
            CloseHandle(consoleOutputRead);
            ClosePseudoConsole(console);
            return false;
        }
        CloseHandle(processInfo.hThread);
        processHandle = processInfo.hProcess;
        pseudoConsole = console;
        inputHandle = consoleInputWrite;
        outputHandle = consoleOutputRead;
        readInterrupted = false;
        running = true;
        return true;
    }

    std::int64_t ShellProcess::read(
        char *buffer,
        const std::size_t maxSize) const {
        if (outputHandle == nullptr) {
            return -1;
        }
        while (!readInterrupted) {
            DWORD available{};
            if (!PeekNamedPipe(outputHandle, nullptr, 0, nullptr, &available, nullptr)) {
                return 0;
            }
            if (available != 0) {
                DWORD count{};
                if (!ReadFile(outputHandle, buffer, static_cast<DWORD>(maxSize), &count, nullptr)) {
                    return -1;
                }
                return count;
            }
            if (WaitForSingleObject(processHandle, 25) != WAIT_TIMEOUT) {
                return 0;
            }
        }
        return 0;
    }

    bool ShellProcess::write(
        const char *buffer,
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

    void ShellProcess::resize(
        const std::uint32_t columns,
        const std::uint32_t rows) const {
        if (pseudoConsole == nullptr) {
            return;
        }
        const auto size = COORD{
            static_cast<SHORT>(std::max(std::uint32_t{1}, columns)),
            static_cast<SHORT>(std::max(std::uint32_t{1}, rows))};
        ResizePseudoConsole(static_cast<HPCON>(pseudoConsole), size);
    }

    void ShellProcess::terminate() {
        if (inputHandle != nullptr) {
            CloseHandle(inputHandle);
            inputHandle = nullptr;
        }
        if (outputHandle != nullptr) {
            CloseHandle(outputHandle);
            outputHandle = nullptr;
        }
        if (pseudoConsole != nullptr) {
            ClosePseudoConsole(static_cast<HPCON>(pseudoConsole));
            pseudoConsole = nullptr;
        }
        if (processHandle != nullptr) {
            if (WaitForSingleObject(processHandle, EXIT_TIMEOUT_MS) != WAIT_OBJECT_0) {
                TerminateProcess(processHandle, 0);
            }
            CloseHandle(processHandle);
            processHandle = nullptr;
        }
        running = false;
    }

#else

    ShellProcess::Command ShellProcess::defaultShell() {
        const auto *shell = std::getenv("SHELL");
        return {(shell == nullptr) || (*shell == '\0') ? "/bin/sh" : shell};
    }

    bool ShellProcess::start(
        const Command &command,
        const std::filesystem::path &workingDirectory,
        const std::uint32_t columns,
        const std::uint32_t rows,
        const ProcessEnvironment &overrides) {
        if (running || command.empty()) {
            return false;
        }

        const auto master = posix_openpt(O_RDWR | O_NOCTTY | O_CLOEXEC);
        if (master == -1) {
            return false;
        }
        if ((grantpt(master) == -1) || (unlockpt(master) == -1)) {
            close(master);
            return false;
        }
        const auto *name = ptsname(master);
        if (name == nullptr) {
            close(master);
            return false;
        }
        const auto slave = open(name, O_RDWR | O_NOCTTY | O_CLOEXEC);
        if (slave == -1) {
            close(master);
            return false;
        }

        auto size = winsize{};
        size.ws_col = static_cast<unsigned short>(std::max(std::uint32_t{1}, columns));
        size.ws_row = static_cast<unsigned short>(std::max(std::uint32_t{1}, rows));
        ioctl(master, TIOCSWINSZ, &size);

        auto arguments = std::vector<char *>{};
        arguments.reserve(command.size() + 1);
        for (const auto &argument : command) {
            arguments.push_back(const_cast<char *>(argument.c_str()));
        }
        arguments.push_back(nullptr);
        const auto directory = workingDirectory.string();
        const auto executable = resolveExecutable(command.front(), workingDirectory);
        if (executable.empty()) {
            close(slave);
            close(master);
            return false;
        }
        auto environment = makeEnvironment(overrides);
        std::vector<char *> environmentEntries;
        environmentEntries.reserve(environment.size() + 1);
        for (auto &entry : environment) {
            environmentEntries.push_back(entry.data());
        }
        environmentEntries.push_back(nullptr);

        const auto childPid = fork();
        if (childPid == -1) {
            close(slave);
            close(master);
            return false;
        }
        if (childPid == 0) {
            close(master);
            if (setsid() == -1) {
                _exit(127);
            }
#ifdef TIOCSCTTY
            if (ioctl(slave, TIOCSCTTY, 0) == -1) {
                _exit(127);
            }
#endif
            if (dup2(slave, STDIN_FILENO) == -1 || dup2(slave, STDOUT_FILENO) == -1 ||
                dup2(slave, STDERR_FILENO) == -1) {
                _exit(127);
            }
            if (slave > STDERR_FILENO) {
                close(slave);
            }
            signal(SIGPIPE, SIG_DFL);
            signal(SIGINT, SIG_DFL);
            signal(SIGQUIT, SIG_DFL);
            signal(SIGTERM, SIG_DFL);
            signal(SIGHUP, SIG_DFL);
            if (!directory.empty() && (chdir(directory.c_str()) != 0)) {
                _exit(127);
            }
            execve(executable.c_str(), arguments.data(), environmentEntries.data());
            _exit(127);
        }

        close(slave);
        pid = childPid;
        masterFd = master;
        readInterrupted = false;
        running = true;
        return true;
    }

    std::int64_t ShellProcess::read(
        char *buffer,
        const std::size_t maxSize) const {
        if (masterFd == -1) {
            return -1;
        }
        while (!readInterrupted) {
            pollfd descriptor{masterFd, POLLIN, 0};
            const auto ready = poll(&descriptor, 1, 25);
            if (ready == 0 || (ready < 0 && errno == EINTR)) {
                continue;
            }
            if (ready < 0) {
                return -1;
            }
            const auto count = ::read(masterFd, buffer, maxSize);
            if (count < 0 && errno == EINTR) {
                continue;
            }
            return count < 0 && errno == EIO ? 0 : count;
        }
        return 0;
    }

    bool ShellProcess::write(
        const char *buffer,
        const std::size_t size) const {
        if (masterFd == -1) {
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
            const auto count = ::write(masterFd, buffer + written, size - written);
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

    void ShellProcess::resize(
        const std::uint32_t columns,
        const std::uint32_t rows) const {
        if (masterFd == -1) {
            return;
        }
        auto size = winsize{};
        size.ws_col = static_cast<unsigned short>(std::max(std::uint32_t{1}, columns));
        size.ws_row = static_cast<unsigned short>(std::max(std::uint32_t{1}, rows));
        ioctl(masterFd, TIOCSWINSZ, &size);
    }

    void ShellProcess::terminate() {
        if (pid != -1) {
            kill(pid, SIGHUP);
            reapChild();
            pid = -1;
        }
        if (masterFd != -1) {
            close(masterFd);
            masterFd = -1;
        }
        running = false;
    }

    std::string ShellProcess::resolveExecutable(
        const std::string &command,
        const std::filesystem::path &workingDirectory) {
        if (command.contains('/')) {
            return command;
        }
        const auto *pathVariable = std::getenv("PATH");
        const auto searchPath = std::string_view{pathVariable == nullptr ? "/bin:/usr/bin" : pathVariable};
        for (const auto component : searchPath | std::views::split(':')) {
            const std::filesystem::path directory{std::string{component.begin(), component.end()}};
            const auto candidate = directory / command;
            const auto resolved = candidate.is_absolute() ? candidate : workingDirectory / candidate;
            if (access(resolved.c_str(), X_OK) == 0) {
                return candidate.string();
            }
        }
        return {};
    }

    std::vector<std::string> ShellProcess::makeEnvironment(const ProcessEnvironment &overrides) {
        std::vector<std::string> environment{"TERM=xterm-256color", "COLORTERM=truecolor"};
        auto entries = environ;
        for (; *entries != nullptr; ++entries) {
            const std::string_view entry{*entries};
            if (!entry.starts_with("TERM=") && !entry.starts_with("COLORTERM=") && !entry.starts_with("LINES=") &&
                !entry.starts_with("COLUMNS=")) {
                environment.emplace_back(entry);
            }
        }
        for (const auto &[name, value] : overrides) {
            const auto prefix = name + '=';
            std::erase_if(environment, [&prefix](const auto &entry) { return entry.starts_with(prefix); });
            environment.push_back(prefix + value);
        }
        return environment;
    }

    void ShellProcess::reapChild() {
        int status{};
        for (auto attempt = 0; attempt < EXIT_ATTEMPTS; ++attempt) {
            int result;
            do {
                result = waitpid(pid, &status, WNOHANG);
            } while (result == -1 && errno == EINTR);
            if (result != 0) {
                return;
            }
            std::this_thread::sleep_for(EXIT_DELAY);
        }
        kill(pid, SIGKILL);
        while (waitpid(pid, &status, 0) == -1 && errno == EINTR) {
        }
    }

#endif

}
