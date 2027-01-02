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
#include <windows.h>

module etabli.tool_launcher;

import std;

namespace etabli {
    namespace {
        void appendArgument(
            std::wstring &commandLine,
            std::wstring_view argument) {
            if (argument.find(L'\0') != std::wstring_view::npos) {
                throw std::invalid_argument("Invalid process argument");
            }

            commandLine.push_back(L'"');
            std::size_t backslashes{};
            for (const auto character : argument) {
                if (character == L'\\') {
                    ++backslashes;
                    continue;
                }
                commandLine.append(character == L'"' ? 2 * backslashes + 1 : backslashes, L'\\');
                commandLine.push_back(character);
                backslashes = 0;
            }
            commandLine.append(2 * backslashes, L'\\');
            commandLine.push_back(L'"');
        }
    }

    void launchTool(
        const std::filesystem::path &executable,
        std::span<const std::filesystem::path::string_type> arguments) {
        if (executable.empty()) {
            throw std::invalid_argument("Invalid executable path");
        }

        std::wstring commandLine;
        appendArgument(commandLine, executable.native());
        for (const auto &argument : arguments) {
            commandLine.push_back(L' ');
            appendArgument(commandLine, argument);
        }

        STARTUPINFOW startup{};
        startup.cb = sizeof(startup);
        PROCESS_INFORMATION process{};
        if (!CreateProcessW(
                executable.c_str(),
                commandLine.data(),
                nullptr,
                nullptr,
                FALSE,
                DETACHED_PROCESS,
                nullptr,
                nullptr,
                &startup,
                &process)) {
            throw std::system_error(static_cast<int>(GetLastError()), std::system_category());
        }
        CloseHandle(process.hThread);
        CloseHandle(process.hProcess);
    }
}
