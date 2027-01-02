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

export module etabli.edit.sources.lsp_process;

import std;

export namespace etabli::edit {

    class ServerProcess {
    public:
        ServerProcess() = default;

        ~ServerProcess();

        ServerProcess(const ServerProcess &) = delete;
        ServerProcess &operator=(const ServerProcess &) = delete;

        bool start(const std::vector<std::string> &command,
                   const std::filesystem::path &workingDirectory);

        std::int64_t read(char *buffer,
                          std::size_t maxSize) const;

        bool write(const char *buffer,
                   std::size_t size) const;

        void closeInput();

        void terminate();

        void closeOutput();

        auto isRunning() const { return running; }

    private:
        static constexpr auto EXIT_ATTEMPTS{20};
        static constexpr auto EXIT_DELAY{std::chrono::milliseconds{25}};
        static constexpr auto EXIT_TIMEOUT_MS{500};

        bool running{false};
#ifdef _WIN32
        void *processHandle{nullptr};
        void *jobHandle{nullptr};
        void *inputHandle{nullptr};
        void *outputHandle{nullptr};
#else
        int pid{-1};
        int inputFd{-1};
        int outputFd{-1};
#endif
    };

}
