module;
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <shellapi.h>
#include <windows.h>
#else
#include <cerrno>
#include <spawn.h>
#include <sys/wait.h>

extern char **environ;
#endif

module etabli.edit.sources.actions;

import std;
import etabli.context;
import etabli.edit.events;
import etabli.event_manager;
import etabli.locale;
import etabli.log;
import etabli.types;

namespace etabli::edit {
    namespace {
        void previewHtml(
            const unique_id windowId,
            const std::filesystem::path &path) {
#ifdef _WIN32
            const auto result = ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
            if (reinterpret_cast<std::intptr_t>(result) > 32) {
                return;
            }
#else
            auto program = std::string{"xdg-open"};
            auto filename = path.string();
            auto arguments = std::array{program.data(), filename.data(), static_cast<char *>(nullptr)};
            pid_t child{};
            if (posix_spawnp(&child, program.c_str(), nullptr, nullptr, arguments.data(), environ) == 0) {
                std::thread{[child] {
                    while (waitpid(child, nullptr, 0) == -1 && errno == EINTR) {
                    }
                }}.detach();
                return;
            }
#endif
            ctx().events.pushFrom(windowId, LOG_MESSAGE, {LogLevel::ERROR, _T("source_preview_failed")});
        }

        void runPython(
            const unique_id windowId,
            const std::filesystem::path &path) {
            const auto filename = path.u8string();
#ifdef _WIN32
            const auto interpreter = "python.exe";
#else
            const auto interpreter = "python3";
#endif
            ctx().events.pushFrom(
                windowId,
                RUN_TERMINAL_COMMAND,
                {{interpreter, std::string{filename.begin(), filename.end()}}, path.parent_path()});
        }
    }

    std::span<const SourceAction> getSourceActions() {
        static const std::array actions{
            SourceAction{"eye.svg", "source_preview_html", {".html", ".htm"}, previewHtml},
            SourceAction{"play.svg", "source_run_python", {".py"}, runPython},
        };
        return actions;
    }
}
