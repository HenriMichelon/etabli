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

export module etabli.edit.term.session;

import std;
import etabli.process_options;
import etabli.edit.term.emulator;
import etabli.edit.term.shell;

export namespace etabli::edit {

    class TerminalSession {
    public:
        using OutputCallback = std::function<void()>;

        static constexpr std::size_t READ_BUFFER_SIZE{16 * 1024};

        TerminalSession();

        ~TerminalSession();

        TerminalSession(const TerminalSession &) = delete;
        TerminalSession &operator=(const TerminalSession &) = delete;

        void setEnvironment(ProcessEnvironment environment);
        void setCommand(const std::vector<std::string> &arguments);
        void setOnData(std::function<void(const std::string &)> callback);
        void appendOutput(const std::string &data);

        bool start(
            const std::filesystem::path &workingDirectory,
            std::size_t columns,
            std::size_t rows);

        void stop();

        bool restart(
            const std::filesystem::path &workingDirectory,
            std::size_t columns,
            std::size_t rows);

        auto isRunning() const { return running; }

        auto hasStarted() const { return started; }

        void write(const std::string &text) const;

        void paste(const std::string &text) const;

        void resize(
            std::size_t columns,
            std::size_t rows);

        auto &getEmulator() { return emulator; }

        const auto &getEmulator() const { return emulator; }

        void setOnOutput(const OutputCallback &callback) { onOutput = callback; }

    private:
        struct Pending {
            std::mutex mutex;
            std::deque<std::string> batches;
            bool exited{false};
            std::atomic<bool> scheduled{false};
            std::atomic<bool> alive{true};
        };

        TerminalEmulator emulator;
        ShellProcess shell;
        ShellProcess::Command command;
        ProcessEnvironment environment;
        std::size_t columns{TerminalEmulator::DEFAULT_COLUMNS};
        std::size_t rows{TerminalEmulator::DEFAULT_ROWS};
        bool running{false};
        bool started{false};
        std::thread reader;
        std::shared_ptr<Pending> pending;
        OutputCallback onOutput;
        std::function<void(const std::string &)> onData;

        void readLoop(const std::shared_ptr<Pending> &shared);

        void scheduleDrain(const std::shared_ptr<Pending> &shared);

        void drain(const std::shared_ptr<Pending> &shared);

        void joinReader();
    };
}
