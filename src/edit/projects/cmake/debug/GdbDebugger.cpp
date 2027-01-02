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

module etabli.edit.projects.cmake.debug.debugger_gdb;

import std;
import etabli.edit.sources.debug_types;
import etabli.edit.projects.cmake.debug.debugger;
import etabli.edit.projects.cmake.debug.debug_commands;

namespace etabli::edit {

    std::vector<std::string> GdbDebugger::command(
        const std::string &executable,
        const std::filesystem::path &target) const {
        return {
            executable.empty() ? DEFAULT_EXECUTABLE : executable,
            DebugCommands::GDB_QUIET,
            DebugCommands::GDB_NX,
            target.string()};
    }

    const std::string &GdbDebugger::prompt() const {
        static const auto value = std::string{"(gdb)"};
        return value;
    }

    std::vector<std::string> GdbDebugger::setupCommands() const {
        return {
            DebugCommands::GDB_SET_PAGINATION_OFF,
            DebugCommands::GDB_SET_CONFIRM_OFF,
            DebugCommands::GDB_SET_BREAKPOINT_PENDING_ON,
            DebugCommands::GDB_SET_STYLE_ENABLED_OFF,
            DebugCommands::GDB_HANDLE_SIGCHLD_NOSTOP_NOPRINT_PASS};
    }

    std::string GdbDebugger::setBreakpointCommand(
        const std::filesystem::path &file,
        const std::size_t line) const {
        return std::format(DebugCommands::GDB_BREAK, file.string(), line);
    }

    std::string GdbDebugger::removeBreakpointCommand(
        const std::filesystem::path &file,
        const std::size_t line) const {
        return std::format(DebugCommands::GDB_CLEAR, file.string(), line);
    }

    std::string GdbDebugger::runCommand(
        const std::filesystem::path &outputFile,
        const std::string &params) const {
        const auto run = DebugCommands::GDB_RUN + (params.empty() ? std::string{} : " " + params);
        if (outputFile.empty()) {
            return run;
        }
#ifdef _WIN32
        return run + " > \"" + outputFile.string() + "\"";
#else

        auto quoted = std::string{"'"};
        for (const auto value : outputFile.string()) {
            quoted += value == '\'' ? "'\\''" : std::string{value};
        }
        return run + " > " + quoted + "'";
#endif
    }

    std::string GdbDebugger::continueCommand() const { return DebugCommands::GDB_CONTINUE; }

    std::string GdbDebugger::stepIntoCommand() const { return DebugCommands::GDB_STEP; }

    std::string GdbDebugger::stepOverCommand() const { return DebugCommands::GDB_NEXT; }

    std::string GdbDebugger::stepOutCommand() const { return DebugCommands::GDB_FINISH; }

    std::string GdbDebugger::threadsCommand() const { return DebugCommands::GDB_INFO_THREADS; }

    std::string GdbDebugger::selectThreadCommand(const std::string &id) const { return DebugCommands::GDB_THREAD + id; }

    std::string GdbDebugger::stackTraceCommand() const { return DebugCommands::GDB_BACKTRACE; }

    std::string GdbDebugger::selectFrameCommand(const std::size_t index) const {
        return DebugCommands::GDB_FRAME + std::to_string(index);
    }

    std::vector<std::string> GdbDebugger::variableCommands() const {
        return {DebugCommands::GDB_INFO_ARGS, DebugCommands::GDB_INFO_LOCALS, DebugCommands::GDB_PRINT_THIS};
    }

    std::vector<DebugVariable> GdbDebugger::variables(const std::string &output) const {
        static const auto variable = std::regex{R"(^([A-Za-z_][A-Za-z0-9_]*)\s*=\s*(.*?)\r?$)"};
        static const auto thisObject = std::regex{R"(^\$[0-9]+\s*=\s*(.*?)\r?$)"};
        return parseVariables(output, [](const std::string &line) -> std::optional<DebugVariable> {
            auto match = std::smatch{};
            if (std::regex_match(line, match, variable)) {
                return DebugVariable{.name = match[1].str(), .value = match[2].str()};
            }
            if (std::regex_match(line, match, thisObject)) {
                return DebugVariable{.name = "this", .value = match[1].str()};
            }
            return std::nullopt;
        });
    }

    std::string GdbDebugger::evaluateCommand(const std::string &expression) const {
        return DebugCommands::GDB_PRINT + expression;
    }

}
