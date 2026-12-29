module;
#include <windows.h>
module etabli.process_runner;

import std;

namespace etabli {

    ProcessRunner::ProcessRunner(
        const std::string &command,
        const std::filesystem::path &workingDirectory,
        LineCallback onLine,
        ExitCallback onExit,
        bool pipeInput,
        std::function<void(std::string_view)> onStdoutChunk,
        std::map<
            std::string,
            std::filesystem::path> environment)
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
            throw;
        }
    }

    ProcessRunner::~ProcessRunner() { stop(); }

    bool ProcessRunner::isRunning() const { return running.load(); }

    void ProcessRunner::start() {
        if (command.empty()) {
            throw std::runtime_error("ProcessRunner: empty command");
        }
        auto environmentBlock = std::wstring{};
        if (!environment.empty()) {
            const auto freeEnvironment = [](wchar_t *block) { FreeEnvironmentStringsW(block); };
            const auto inherited = std::unique_ptr<wchar_t, decltype(freeEnvironment)>{
                GetEnvironmentStringsW(),
                freeEnvironment};
            if (!inherited) {
                throw std::runtime_error("ProcessRunner: failed to read process environment");
            }
            const auto less = [](const std::wstring &left, const std::wstring &right) {
                return CompareStringOrdinal(left.c_str(), -1, right.c_str(), -1, TRUE) == CSTR_LESS_THAN;
            };
            auto values = std::map<std::wstring, std::wstring, decltype(less)>{less};
            for (auto entry = inherited.get(); *entry;) {
                const auto setting = std::wstring{entry};
                const auto separator = setting.find(L'=', 1);
                if (separator != std::wstring::npos) {
                    values.emplace(setting.substr(0, separator), setting.substr(separator + 1));
                }
                entry += setting.size() + 1;
            }
            for (const auto &[name, value] : environment) {
                values.insert_or_assign(std::wstring{name.begin(), name.end()}, value.native());
            }
            for (const auto &[name, value] : values) {
                environmentBlock += name + L'=' + value;
                environmentBlock += L'\0';
            }
            environmentBlock += L'\0';
        }
        auto security = SECURITY_ATTRIBUTES{sizeof(SECURITY_ATTRIBUTES), nullptr, TRUE};
        HANDLE stdoutWrite{nullptr}, stderrWrite{nullptr};
        const auto closeWrites = [&] {
            if (stdoutWrite) {
                CloseHandle(stdoutWrite);
            }
            if (stderrWrite) {
                CloseHandle(stderrWrite);
            }
        };
        if (!CreatePipe(&stdoutHandle, &stdoutWrite, &security, 0) ||
            !CreatePipe(&stderrHandle, &stderrWrite, &security, 0) ||
            !SetHandleInformation(stdoutHandle, HANDLE_FLAG_INHERIT, 0) ||
            !SetHandleInformation(stderrHandle, HANDLE_FLAG_INHERIT, 0)) {
            closeWrites();
            throw std::runtime_error("ProcessRunner: failed to create output pipes");
        }
        stopEvent = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        jobHandle = CreateJobObjectW(nullptr, nullptr);
        auto limits = JOBOBJECT_EXTENDED_LIMIT_INFORMATION{};
        limits.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE;
        if (!stopEvent || !jobHandle ||
            !SetInformationJobObject(jobHandle, JobObjectExtendedLimitInformation, &limits, sizeof(limits))) {
            closeWrites();
            throw std::runtime_error("ProcessRunner: failed to initialize process job");
        }
        const auto length = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, command.c_str(), -1, nullptr, 0);
        if (!length) {
            closeWrites();
            throw std::runtime_error("ProcessRunner: invalid UTF-8 command");
        }
        auto commandLine = std::wstring(length, L'\0');
        MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, command.c_str(), -1, commandLine.data(), length);
        auto startup = STARTUPINFOW{};
        startup.cb = sizeof(startup);
        startup.dwFlags = STARTF_USESTDHANDLES;
        startup.hStdOutput = stdoutWrite;
        startup.hStdError = stderrWrite;
        if (pipeInput) {
            if (!CreatePipe(&startup.hStdInput, &stdinHandle, &security, 0) ||
                !SetHandleInformation(stdinHandle, HANDLE_FLAG_INHERIT, 0)) {
                if (startup.hStdInput) {
                    CloseHandle(startup.hStdInput);
                }
                closeWrites();
                throw std::runtime_error("ProcessRunner: failed to create input pipe");
            }
        } else {
            startup.hStdInput = CreateFileW(
                L"NUL",
                GENERIC_READ,
                FILE_SHARE_READ | FILE_SHARE_WRITE,
                &security,
                OPEN_EXISTING,
                FILE_ATTRIBUTE_NORMAL,
                nullptr);
        }
        if (startup.hStdInput == INVALID_HANDLE_VALUE) {
            closeWrites();
            throw std::runtime_error("ProcessRunner: failed to open stdin");
        }
        auto process = PROCESS_INFORMATION{};
        const auto started = CreateProcessW(
            nullptr,
            commandLine.data(),
            nullptr,
            nullptr,
            TRUE,
            CREATE_NO_WINDOW | CREATE_SUSPENDED | CREATE_UNICODE_ENVIRONMENT,
            environmentBlock.empty() ? nullptr : environmentBlock.data(),
            workingDirectory.empty() ? nullptr : workingDirectory.c_str(),
            &startup,
            &process);
        CloseHandle(startup.hStdInput);
        closeWrites();
        if (!started) {
            throw std::runtime_error(std::string{"ProcessRunner: failed to launch command: "} + command);
        }
        processHandle = process.hProcess;
        if (!AssignProcessToJobObject(jobHandle, processHandle) || ResumeThread(process.hThread) == DWORD(-1)) {
            TerminateProcess(processHandle, 1);
            CloseHandle(process.hThread);
            throw std::runtime_error("ProcessRunner: failed to start process job");
        }
        CloseHandle(process.hThread);
        running = true;
        worker = std::thread([this] { run(); });
    }

    void ProcessRunner::run() {
        auto stdoutBuffer = std::string{};
        auto stderrBuffer = std::string{};
        auto stdoutOpen = true;
        auto stderrOpen = true;
        const auto readAvailable = [&](HANDLE handle, std::string &buffer, ProcessStreamType type, bool &open) {
            DWORD available{0};
            if (!PeekNamedPipe(handle, nullptr, 0, nullptr, &available, nullptr)) {
                open = false;
                return;
            }
            if (!available) {
                return;
            }
            char chunk[4096];
            DWORD count{0};
            if (!ReadFile(handle, chunk, std::min<DWORD>(available, sizeof(chunk)), &count, nullptr) || !count) {
                open = false;
                return;
            }
            if (type == ProcessStreamType::STDOUT && onStdoutChunk) {
                onStdoutChunk({chunk, count});
                return;
            }
            buffer.append(chunk, count);
            std::size_t pos;
            while ((pos = buffer.find('\n')) != std::string::npos) {
                auto line = buffer.substr(0, pos);
                if (!line.empty() && line.back() == '\r') {
                    line.pop_back();
                }
                buffer.erase(0, pos + 1);
                if (onLine) {
                    onLine(type, line);
                }
            }
        };
        auto stopping = false;
        auto deadline = std::chrono::steady_clock::time_point{};
        while (true) {
            if (!stopping && WaitForSingleObject(stopEvent, 0) == WAIT_OBJECT_0) {
                stopping = true;
                TerminateJobObject(jobHandle, 1);
                deadline = std::chrono::steady_clock::now() + KILL_TIMEOUT;
            }
            if (stdoutOpen) {
                readAvailable(stdoutHandle, stdoutBuffer, ProcessStreamType::STDOUT, stdoutOpen);
            }
            if (stderrOpen) {
                readAvailable(stderrHandle, stderrBuffer, ProcessStreamType::STDERR, stderrOpen);
            }
            if (!stdoutOpen && !stderrOpen && WaitForSingleObject(processHandle, 0) == WAIT_OBJECT_0) {
                break;
            }
            if (stopping && std::chrono::steady_clock::now() >= deadline) {
                break;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds{1});
        }
        if (!stdoutBuffer.empty() && onLine) {
            onLine(ProcessStreamType::STDOUT, stdoutBuffer);
        }
        if (!stderrBuffer.empty() && onLine) {
            onLine(ProcessStreamType::STDERR, stderrBuffer);
        }
        DWORD exitCode{1};
        GetExitCodeProcess(processHandle, &exitCode);
        running = false;
        if (onExit) {
            onExit(static_cast<int>(exitCode));
        }
    }

    void ProcessRunner::terminate() const {
        if (stopEvent) {
            SetEvent(stopEvent);
        }
    }

    bool ProcessRunner::writeInput(std::string_view input) const {
        if (!stdinHandle || !running) {
            return false;
        }
        while (!input.empty()) {
            const auto size = static_cast<DWORD>(std::min<std::size_t>(input.size(), MAXDWORD));
            DWORD sent{};
            if (!WriteFile(stdinHandle, input.data(), size, &sent, nullptr) || !sent) {
                return false;
            }
            input.remove_prefix(sent);
        }
        return true;
    }

    void ProcessRunner::stop() noexcept {
        terminate();
        if (worker.joinable()) {
            worker.join();
        }
        for (auto *handle : {&jobHandle, &processHandle, &stdinHandle, &stdoutHandle, &stderrHandle, &stopEvent}) {
            if (*handle) {
                CloseHandle(*handle);
                *handle = nullptr;
            }
        }
        running = false;
    }

}
