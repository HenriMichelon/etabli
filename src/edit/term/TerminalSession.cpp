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

module etabli.edit.term.session;

import std;
import etabli.process_options;
import etabli.context;
import etabli.deferred_actions;
import etabli.edit.term.emulator;
import etabli.edit.term.shell;

namespace etabli::edit {

    TerminalSession::TerminalSession() : command{ShellProcess::defaultShell()} {
        emulator.setOnResponse([this](const std::string &response) { write(response); });
    }

    TerminalSession::~TerminalSession() { stop(); }

    void TerminalSession::setEnvironment(ProcessEnvironment environment) { this->environment = std::move(environment); }

    void TerminalSession::setCommand(const std::vector<std::string> &arguments) {
        command.clear();
        command.reserve(arguments.size());
        for (const auto &argument : arguments) {
            command.push_back(std::filesystem::path{std::u8string{argument.begin(), argument.end()}}.native());
        }
    }

    void TerminalSession::setOnData(std::function<void(const std::string &)> callback) { onData = std::move(callback); }

    void TerminalSession::appendOutput(const std::string &data) {
        emulator.write(data);
        if (onOutput) {
            onOutput();
        }
    }

    bool TerminalSession::start(
        const std::filesystem::path &workingDirectory,
        const std::size_t columns,
        const std::size_t rows) {
        if (running) {
            return true;
        }
        started = true;
        this->columns = std::max(std::size_t{1}, columns);
        this->rows = std::max(std::size_t{1}, rows);
        emulator.resize(this->columns, this->rows);
        const auto shared = std::make_shared<Pending>();
        if (!shell.start(
                command,
                workingDirectory,
                static_cast<std::uint32_t>(this->columns),
                static_cast<std::uint32_t>(this->rows),
                environment)) {
            return false;
        }
        pending = shared;
        running = true;
        reader = std::thread{[this, shared] { readLoop(shared); }};
        return true;
    }

    void TerminalSession::stop() {
        if (pending != nullptr) {
            pending->alive = false;
        }
        running = false;
        shell.interruptRead();
        joinReader();
        shell.terminate();
        pending = nullptr;
    }

    bool TerminalSession::restart(
        const std::filesystem::path &workingDirectory,
        const std::size_t columns,
        const std::size_t rows) {
        stop();
        emulator.reset();
        emulator.resize(std::max(std::size_t{1}, columns), std::max(std::size_t{1}, rows));
        return start(workingDirectory, columns, rows);
    }

    void TerminalSession::joinReader() {
        if (reader.joinable()) {
            reader.join();
        }
    }

    void TerminalSession::write(const std::string &text) const {
        if (!running || text.empty()) {
            return;
        }
        shell.write(text.data(), text.size());
    }

    void TerminalSession::paste(const std::string &text) const {
        if (!running || text.empty()) {
            return;
        }
        if (emulator.isBracketedPaste()) {
            write("\x1b[200~" + text + "\x1b[201~");
        } else {
            write(text);
        }
    }

    void TerminalSession::resize(
        const std::size_t columns,
        const std::size_t rows) {
        const auto wantedColumns = std::max(std::size_t{1}, columns);
        const auto wantedRows = std::max(std::size_t{1}, rows);
        if ((wantedColumns == this->columns) && (wantedRows == this->rows)) {
            return;
        }
        this->columns = wantedColumns;
        this->rows = wantedRows;
        emulator.resize(wantedColumns, wantedRows);
        if (running) {
            shell.resize(static_cast<std::uint32_t>(wantedColumns), static_cast<std::uint32_t>(wantedRows));
        }
    }

    void TerminalSession::readLoop(const std::shared_ptr<Pending> &shared) {
        auto buffer = std::vector<char>(READ_BUFFER_SIZE);
        while (true) {
            const auto count = shell.read(buffer.data(), buffer.size());
            if (!shared->alive.load()) {
                return;
            }
            if (count <= 0) {
                auto lock = std::scoped_lock{shared->mutex};
                shared->exited = true;
                break;
            }
            {
                auto lock = std::scoped_lock{shared->mutex};
                const auto size = static_cast<std::size_t>(count);
                if (shared->batches.empty() || shared->batches.back().size() + size > READ_BUFFER_SIZE) {
                    shared->batches.emplace_back();
                }
                shared->batches.back().append(buffer.data(), size);
            }
            scheduleDrain(shared);
        }
        scheduleDrain(shared);
    }

    void TerminalSession::scheduleDrain(const std::shared_ptr<Pending> &shared) {
        if (shared->scheduled.exchange(true)) {
            return;
        }
        ctx().defer.push([this, shared] {
            shared->scheduled = false;
            if (!shared->alive.load()) {
                return;
            }
            drain(shared);
        });
    }

    void TerminalSession::drain(const std::shared_ptr<Pending> &shared) {
        auto data = std::string{};
        auto exited = false;
        auto moreOutput = false;
        {
            auto lock = std::scoped_lock{shared->mutex};
            if (!shared->batches.empty()) {
                data.swap(shared->batches.front());
                shared->batches.pop_front();
            }
            moreOutput = !shared->batches.empty();
            if (!moreOutput) {
                exited = std::exchange(shared->exited, false);
            }
        }
        if (moreOutput) {
            scheduleDrain(shared);
        }
        if (!data.empty()) {
            emulator.write(data);
            if (onData) {
                onData(data);
            }
        }
        if (!shared->alive.load()) {
            return;
        }
        if (exited && running) {
            running = false;
            joinReader();
            shell.terminate();
        }
        if ((!data.empty() || exited) && onOutput) {
            onOutput();
        }
    }

}
