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

export module etabli.edit.projects.cmake.debug.native_session;

import std;
import etabli.process_options;
import etabli.edit.launch_output_directory;
import etabli.edit.projects.cmake.debug.debugger;
import etabli.edit.sources.debug_session;
import etabli.edit.term.session;

export namespace etabli::edit {
    class NativeDebugSession final : public DebugSession {
    public:
        NativeDebugSession(
            const std::shared_ptr<Debugger> &debugger,
            const std::string &debuggerExecutable,
            const std::filesystem::path &target,
            const std::filesystem::path &directory,
            const std::vector<std::string> &arguments = {},
            ProcessEnvironment environment = {});
        ~NativeDebugSession() override;

        std::shared_ptr<TerminalSession> getTerminalSession() const override { return terminal; }
        void launch(const std::vector<Breakpoint> &breakpoints) override;
        void setBreakpoint(
            const std::filesystem::path &file,
            std::size_t line,
            bool enabled) override;
        void evaluate(
            const std::string &expression,
            const EvaluationCallback &callback) override;
        void expandVariable(
            const std::string &expression,
            const std::function<void(std::optional<Variable>)> &callback) override;
        void resume() override;
        void pause() override;
        void stepInto() override;
        void stepOver() override;
        void stepOut() override;
        void selectFrame(std::size_t index) override;
        void selectThread(const std::string &id) override;
        void stop() override;
        std::string readOutput() override;

    private:
        struct Command {
            std::string text;
            std::function<void(const std::string &output)> callback;
            bool resumes{false};
            bool stackTrace{false};
            bool reportsLocation{false};
            bool reportsExecutionLocation{false};
        };

        std::shared_ptr<TerminalSession> terminal;
        std::filesystem::path directory;
        bool stopped{false};
        std::shared_ptr<Debugger> debugger;
        std::string commandLineParams;
        std::deque<Command> commands;
        std::optional<Command> active;
        std::string output;
        bool ready{false};
        bool stopRefreshRequested{false};
        std::unique_ptr<LaunchOutputDirectory> outputDirectory;
        std::filesystem::path outputFile;
        std::streamoff outputOffset{0};

        void enqueue(
            const std::string &command,
            bool resumes = false);
        static std::string stripTerminalSequences(const std::string &text);
        void process(const std::string &data);
        void completed(const std::string &response);
        void sendNext();
        static void reportLocation(
            const std::string &response,
            const LocationCallback &callback);
        void requestStackTrace();
        void requestThreads();
        void requestVariables();
        static std::vector<Frame> parseStackTrace(const std::string &response);
    };

}
