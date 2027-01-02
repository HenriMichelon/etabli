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

export module etabli.edit.sources.debug_session;

import std;
import etabli.edit.sources.debug_actions;
import etabli.edit.sources.debug_types;
import etabli.edit.term.session;

export namespace etabli::edit {

    class DebugSession {
    public:
        enum class State { STARTING, RUNNING, STOPPED, TERMINATED };

        using Breakpoint = DebugBreakpoint;

        struct Frame {
            std::size_t index{0};
            std::string function;
            std::filesystem::path file;
            std::size_t line{0};
        };

        using Variable = DebugVariable;
        using Thread = DebugThread;
        using ThreadsCallback = std::function<void(const std::vector<Thread> &)>;

        using EvaluationCallback = std::function<void(const std::string &value)>;
        using LocationCallback = std::function<void(const std::filesystem::path &file, std::size_t line)>;
        using StateCallback = std::function<void(State state)>;
        using StackCallback = std::function<void(const std::vector<Frame> &frames)>;
        using VariablesCallback = std::function<void(const std::vector<Variable> &variables)>;

        DebugSession() = default;
        virtual ~DebugSession() = default;

        DebugSession(const DebugSession &) = delete;
        DebugSession &operator=(const DebugSession &) = delete;

        virtual std::shared_ptr<TerminalSession> getTerminalSession() const { return {}; }

        virtual void launch(const std::vector<Breakpoint> &breakpoints) = 0;
        virtual void setBreakpoint(
            const std::filesystem::path &file,
            std::size_t line,
            bool enabled) = 0;
        virtual void evaluate(
            const std::string &,
            const EvaluationCallback &callback) {
            if (callback) {
                callback({});
            }
        }
        virtual void expandVariable(
            const std::string &,
            const std::function<void(std::optional<Variable>)> &callback) {
            if (callback) {
                callback(std::nullopt);
            }
        }
        virtual void resume() = 0;
        virtual void pause() = 0;
        virtual void stepInto() = 0;
        virtual void stepOver() = 0;
        virtual void stepOut() = 0;
        virtual void selectFrame(std::size_t) {}
        virtual void selectThread(const std::string &) {}
        virtual void stop() = 0;

        void setOnLocation(const LocationCallback &callback) { onLocation = callback; }

        void setOnExecutionLocation(const LocationCallback &callback) { onExecutionLocation = callback; }

        void setOnState(const StateCallback &callback) { onState = callback; }

        void setOnStack(const StackCallback &callback) { onStack = callback; }

        void setOnVariables(const VariablesCallback &callback) { onVariables = callback; }

        void setOnThreads(const ThreadsCallback &callback) { onThreads = callback; }

        State getState() const { return state; }

        bool isStopped() const { return state == State::STOPPED; }

        virtual std::string readOutput() { return {}; }

    protected:
        LocationCallback onLocation;
        LocationCallback onExecutionLocation;
        StateCallback onState;
        StackCallback onStack;
        ThreadsCallback onThreads;
        VariablesCallback onVariables;
        void setState(State next) {
            state = next;
            if (onState) {
                onState(state);
            }
        }

    private:
        State state{State::TERMINATED};
    };
}
