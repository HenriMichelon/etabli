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

module etabli.edit.projects.cmake.debug.debugger_lldb;

import std;
import etabli.edit.sources.debug_types;
import etabli.edit.projects.cmake.debug.debugger;
import etabli.edit.projects.cmake.debug.debug_commands;
import etabli.edit.projects.cmake.commands;

namespace etabli::edit {

    std::vector<std::string> LldbDebugger::command(
        const std::string &executable,
        const std::filesystem::path &target) const {
        return {
            (executable.empty() || (executable == Commands::LLDB_EXECUTABLE)) ? DEFAULT_EXECUTABLE : executable,
            DebugCommands::LLDB_NO_LLDBINIT,

            DebugCommands::LLDB_SOURCE_QUIETLY,
            DebugCommands::LLDB_NO_USE_COLORS,

            DebugCommands::LLDB_ONE_LINE_BEFORE_FILE,
            DebugCommands::LLDB_SETTINGS_SET_EXISTS_SHOW_STATUSLINE_FALSE,
            DebugCommands::LLDB_ONE_LINE_BEFORE_FILE,
            DebugCommands::LLDB_SETTINGS_SET_EXISTS_SHOW_AUTOSUGGESTION_FALSE,
            DebugCommands::LLDB_ONE_LINE_BEFORE_FILE,
            DebugCommands::LLDB_SETTINGS_SET_EXISTS_TARGET_PRELOAD_SYMBOLS_FALSE,
            DebugCommands::LLDB_ONE_LINE_BEFORE_FILE,
            DebugCommands::LLDB_SETTINGS_SET_EXISTS_SYMBOLS_ENABLE_EXTERNAL_LOOKUP_FALSE,
            DebugCommands::LLDB_ARGUMENT_SEPARATOR,
            target.string()};
    }

    const std::string &LldbDebugger::prompt() const {
        static const auto value = std::string{"(lldb)"};
        return value;
    }

    std::vector<std::string> LldbDebugger::setupCommands() const {
        return {
            DebugCommands::LLDB_SETTINGS_SET_AUTO_CONFIRM_TRUE,

            DebugCommands::LLDB_SETTINGS_SET_FRAME_FORMAT,
            DebugCommands::LLDB_PROCESS_HANDLE_SIGCHLD_PASS_TRUE_STOP_FALSE_NOTIFY_FALSE};
    }

    std::string LldbDebugger::setBreakpointCommand(
        const std::filesystem::path &file,
        const std::size_t line) const {
        return std::format(DebugCommands::LLDB_BREAKPOINT_SET, file.filename().string(), line);
    }

    std::string LldbDebugger::removeBreakpointCommand(
        const std::filesystem::path &file,
        const std::size_t line) const {
        return std::format(DebugCommands::LLDB_BREAKPOINT_CLEAR, file.filename().string(), line);
    }

    std::string LldbDebugger::runCommand(
        const std::filesystem::path &outputFile,
        const std::string &params) const {
        const auto arguments = params.empty() ? std::string{} : " -- " + params;
        if (outputFile.empty()) {
            return DebugCommands::LLDB_PROCESS_LAUNCH + arguments;
        }
        auto quoted = std::string{"\""};
        for (const auto value : outputFile.generic_string()) {
            if ((value == '\\') || (value == '"')) {
                quoted += '\\';
            }
            quoted += value;
        }
        return DebugCommands::LLDB_PROCESS_LAUNCH_STDOUT + quoted + "\"" + arguments;
    }

    std::string LldbDebugger::continueCommand() const { return DebugCommands::LLDB_CONTINUE; }

    std::string LldbDebugger::stepIntoCommand() const { return DebugCommands::LLDB_THREAD_STEP_IN; }

    std::string LldbDebugger::stepOverCommand() const { return DebugCommands::LLDB_THREAD_STEP_OVER; }

    std::string LldbDebugger::stepOutCommand() const { return DebugCommands::LLDB_THREAD_STEP_OUT; }

    std::string LldbDebugger::threadsCommand() const { return DebugCommands::LLDB_THREAD_LIST; }

    std::string LldbDebugger::selectThreadCommand(const std::string &id) const {
        return DebugCommands::LLDB_THREAD_SELECT + id;
    }

    std::string LldbDebugger::stackTraceCommand() const { return DebugCommands::LLDB_THREAD_BACKTRACE; }

    std::string LldbDebugger::selectFrameCommand(const std::size_t index) const {
        return DebugCommands::LLDB_FRAME_SELECT + std::to_string(index);
    }

    std::vector<std::string> LldbDebugger::variableCommands() const {
        return {DebugCommands::LLDB_FRAME_VARIABLE, DebugCommands::LLDB_FRAME_VARIABLE_PTR_DEPTH_1_THIS};
    }

    std::vector<DebugVariable> LldbDebugger::variables(const std::string &output) const {
        static const auto variable = std::regex{R"(^\([^\r\n)]*\)\s+([^\s=]+)\s*=\s*(.*?)\r?$)"};
        return parseVariables(output, [](const std::string &line) -> std::optional<DebugVariable> {
            auto match = std::smatch{};
            if (std::regex_match(line, match, variable)) {
                return DebugVariable{.name = match[1].str(), .value = match[2].str()};
            }
            return std::nullopt;
        });
    }

    std::string LldbDebugger::evaluateCommand(const std::string &expression) const {
        return DebugCommands::LLDB_EXPRESSION + expression;
    }

    std::string LldbDebugger::dereferenceCommand(const std::string &expression) const {

        return DebugCommands::LLDB_DEREFERENCE + expression + ")";
    }

}
