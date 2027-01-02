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

export module etabli.edit.projects.cmake.debug.debugger_lldb;

import std;
import etabli.edit.sources.debug_types;
import etabli.edit.projects.cmake.commands;
import etabli.edit.projects.cmake.debug.debugger;
import etabli.edit.projects.cmake.build_config;

export namespace etabli::edit {

    class LldbDebugger final : public Debugger {
    public:
        static inline const std::string NAME{"LLDB"};
        static inline const std::string DEFAULT_EXECUTABLE{BuildConfig::detectLlvmTool(Commands::LLDB_EXECUTABLE)};

        const std::string &getName() const override { return NAME; }

        const std::string &getDefaultExecutable() const override { return DEFAULT_EXECUTABLE; }

        std::vector<std::string> command(
            const std::string &executable,
            const std::filesystem::path &target) const override;

        const std::string &prompt() const override;
        std::vector<std::string> setupCommands() const override;
        std::string setBreakpointCommand(
            const std::filesystem::path &file,
            std::size_t line) const override;
        std::string removeBreakpointCommand(
            const std::filesystem::path &file,
            std::size_t line) const override;
        std::string runCommand(
            const std::filesystem::path &outputFile,
            const std::string &params = {}) const override;
        std::string continueCommand() const override;
        std::string stepIntoCommand() const override;
        std::string stepOverCommand() const override;
        std::string stepOutCommand() const override;
        std::string threadsCommand() const override;
        std::string selectThreadCommand(const std::string &id) const override;
        std::string stackTraceCommand() const override;
        std::string selectFrameCommand(std::size_t index) const override;
        std::vector<std::string> variableCommands() const override;
        std::vector<DebugVariable> variables(const std::string &output) const override;
        std::string evaluateCommand(const std::string &expression) const override;
        std::string dereferenceCommand(const std::string &expression) const override;
    };

}
