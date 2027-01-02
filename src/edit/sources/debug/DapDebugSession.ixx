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

export module etabli.edit.sources.dap_debug_session;

import std;
import etabli.edit.sources.debug_actions;
import etabli.edit.sources.debug_session;
import etabli.edit.sources.debug_types;
import etabli.json;

export namespace etabli::edit {
    class DapDebugSession : public DebugSession {
    public:
        std::string readOutput() override;
        void setBreakpoint(
            const std::filesystem::path &file,
            std::size_t line,
            bool enabled) override;
        void evaluate(
            const std::string &expression,
            const EvaluationCallback &callback) override;
        void expandVariable(
            const std::string &reference,
            const std::function<void(std::optional<Variable>)> &callback) override;
        void resume() override;
        void pause() override;
        void stepInto() override;
        void stepOver() override;
        void stepOut() override;
        void selectFrame(std::size_t index) override;
        void selectThread(const std::string &id) override;
        void stop() override;

    protected:
        DapDebugSession(
            std::string adapterId,
            bool allowStartupOutput = false);

        void begin(const std::vector<Breakpoint> &locations);
        void initialize();
        void receive(std::string_view bytes);
        void appendOutput(std::string_view text);
        void finish();

        static std::string pathString(const std::filesystem::path &path);
        static std::optional<std::int64_t> parseId(std::string_view text);

        virtual void pollTransport() = 0;
        virtual bool writePacket(std::string_view packet) = 0;
        virtual void closeTransport() = 0;
        virtual void configureLaunch(JsonValue args) const = 0;

    private:
        using Arguments = std::function<void(JsonValue)>;
        using Response = std::function<void(JsonValue, bool)>;

        std::string adapterId;
        bool allowStartupOutput{};
        bool connected{};
        std::string input;
        std::string output;
        std::int64_t sequence{};
        std::map<std::int64_t, Response> responses;
        ProjectBreakpoints breakpoints;
        std::vector<Thread> threads;
        std::vector<Frame> frames;
        std::vector<std::int64_t> frameIds;
        std::int64_t threadId{-1};
        std::optional<std::int64_t> frameId;
        std::size_t revision{};
        bool initialized{};
        bool stopping{};
        std::optional<std::chrono::steady_clock::time_point> deadline;

        void protocolError();
        void dispatch(JsonValue message);
        void request(
            const std::string &command,
            const Arguments &arguments = {},
            const Response &response = {});
        void sendBreakpoints(
            const std::filesystem::path &file,
            const std::set<std::size_t> &lines);
        void moveExecution(const std::string &command);
        void requestThreads();
        void requestStack();
        void publishThreads();
        void inspectFrame(std::size_t index);
    };
}
