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
