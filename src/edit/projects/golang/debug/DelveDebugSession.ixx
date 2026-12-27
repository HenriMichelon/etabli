export module etabli.edit.projects.golang.debug.session;

import std;
import etabli.edit.sources.debug_actions;
import etabli.edit.sources.debug_session;
import etabli.edit.sources.debug_types;
import etabli.json;
import etabli.process_runner;

export namespace etabli::edit {
    class DelveDebugSession final : public DebugSession {
    public:
        DelveDebugSession(
            std::filesystem::path directory,
            std::string command);
        ~DelveDebugSession() override;

        void launch(const std::vector<Breakpoint> &breakpoints) override;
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

    private:
        using Arguments = std::function<void(JsonValue)>;
        using Response = std::function<void(JsonValue, bool)>;

        static constexpr auto INVALID_CONNECTION = std::numeric_limits<std::uintptr_t>::max();

        std::filesystem::path directory;
        std::filesystem::path program;
        std::filesystem::path buildDirectory;
        std::mutex processMutex;
        std::string processOutput;
        unsigned short port{};
        bool processExited{};
        std::unique_ptr<ProcessRunner> process;
        std::uintptr_t connection{INVALID_CONNECTION};
#ifdef _WIN32
        bool winsockStarted{};
#endif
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

        bool connectToDelve(unsigned short port);
        void closeConnection();
        void receive();
        void dispatch(JsonValue message);
        void request(
            const std::string &command,
            const Arguments &arguments = {},
            const Response &response = {});
        void initialize();
        void sendBreakpoints(
            const std::filesystem::path &file,
            const std::set<std::size_t> &lines);
        void moveExecution(const std::string &command);
        void finish();
        void requestThreads();
        void requestStack();
        void publishThreads();
        void inspectFrame(std::size_t index);
    };
}
