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
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <shellapi.h>
#include <windows.h>
#undef ERROR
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
#ifndef _WIN32
import etabli.syntax_highlighters;
import etabli.utils;
#endif

namespace etabli::edit {
    namespace {
        void openInBrowser(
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

        void runScript(
            const unique_id windowId,
            const std::filesystem::path &path,
            std::vector<std::string> arguments) {
            const auto filename = path.u8string();
            arguments.emplace_back(filename.begin(), filename.end());
            ctx().events.pushFrom(windowId, RUN_TERMINAL_COMMAND, {std::move(arguments), path.parent_path()});
        }

#ifndef _WIN32
        void runUnixScript(
            const unique_id windowId,
            const std::filesystem::path &path,
            const std::string_view language,
            const std::string_view defaultInterpreter) {
            if (path.extension().empty()) {
                std::ifstream script{path};
                std::string firstLine;
                std::getline(script, firstLine);
                if (const auto shebang = SyntaxHighlighters::scriptShebang(firstLine);
                    shebang && shebang->language == language) {
                    std::vector<std::string> arguments;
                    arguments.emplace_back(shebang->program);
                    if (!shebang->argument.empty()) {
                        arguments.emplace_back(shebang->argument);
                    }
                    runScript(windowId, path, std::move(arguments));
                    return;
                }
            }
            runScript(windowId, path, {std::string{defaultInterpreter}});
        }

        void runShell(
            const unique_id windowId,
            const std::filesystem::path &path) {
            const auto extension = to_lower(path.extension().string());
            auto interpreter = "bash";
            if (extension == ".zsh") {
                interpreter = "zsh";
            } else if (extension == ".fish") {
                interpreter = "fish";
            }
            runUnixScript(windowId, path, "Shell", interpreter);
        }
#endif

        void runPython(
            const unique_id windowId,
            const std::filesystem::path &path) {
#ifdef _WIN32
            runScript(windowId, path, {"python.exe"});
#else
            runUnixScript(windowId, path, "Python", "python3");
#endif
        }

#ifdef _WIN32
        void runPowerShell(
            const unique_id windowId,
            const std::filesystem::path &path) {
            runScript(windowId, path, {"powershell.exe", "-File"});
        }
#endif
    }

    void openSourceBrowserLink(
        const unique_id windowId,
        const std::string_view url) {
        if ((url.starts_with("https://") || url.starts_with("http://")) &&
            url.find_first_of("\r\n\t") == std::string_view::npos && !url.contains('\0')) {
            openInBrowser(windowId, std::filesystem::path{std::u8string{url.begin(), url.end()}});
        }
    }

    std::span<const SourceAction> getSourceActions() {
        static const std::array actions{
            SourceAction{"eye.svg", "source_preview_html", {".html", ".htm"}, openInBrowser},
            SourceAction{
                "eye.svg",
                "source_preview_markdown",
                {".md", ".markdown"},
                [](const unique_id windowId, const std::filesystem::path &path) {
                    ctx().events.pushFrom(windowId, OPEN_MARKDOWN_PREVIEW, path);
                }},
            SourceAction{"play.svg", "source_run_python", {}, runPython, "Python"},
#ifdef _WIN32
            SourceAction{"play.svg", "source_run_powershell", {".ps1"}, runPowerShell, "PowerShell"},
#else
            SourceAction{"play.svg", "source_run_shell", {}, runShell, "Shell"},
#endif
        };
        return actions;
    }
}
