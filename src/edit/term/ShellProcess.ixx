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

export module etabli.edit.term.shell;

import std;
import etabli.process_options;

export namespace etabli::edit {

    class ShellProcess {
    public:
        static constexpr std::uint32_t DEFAULT_COLUMNS{80};
        static constexpr std::uint32_t DEFAULT_ROWS{24};

        ShellProcess() = default;

        ~ShellProcess();

        ShellProcess(const ShellProcess &) = delete;
        ShellProcess &operator=(const ShellProcess &) = delete;

        using Command = std::vector<std::filesystem::path::string_type>;

        static Command defaultShell();

        bool start(
            const Command &command,
            const std::filesystem::path &workingDirectory,
            std::uint32_t columns = DEFAULT_COLUMNS,
            std::uint32_t rows = DEFAULT_ROWS,
            const ProcessEnvironment &environment = {});

        std::int64_t read(
            char *buffer,
            std::size_t maxSize) const;

        bool write(
            const char *buffer,
            std::size_t size) const;

        void resize(
            std::uint32_t columns,
            std::uint32_t rows) const;

        void terminate();

        void interruptRead();

    private:
        static constexpr auto EXIT_ATTEMPTS{20};
        static constexpr auto EXIT_DELAY{std::chrono::milliseconds{25}};
        static constexpr auto EXIT_TIMEOUT_MS{500};

        bool running{false};
        std::atomic<bool> readInterrupted{false};
#ifdef _WIN32
        void *pseudoConsole{nullptr};
        void *processHandle{nullptr};
        void *inputHandle{nullptr};
        void *outputHandle{nullptr};
#else
        int pid{-1};
        int masterFd{-1};
#endif

#ifdef _WIN32
        static std::wstring quoteArgument(const std::wstring &argument);
#else
        static std::string resolveExecutable(
            const std::string &command,
            const std::filesystem::path &workingDirectory);
        static std::vector<std::string> makeEnvironment(const ProcessEnvironment &overrides);

        void reapChild();

#endif
    };

}
