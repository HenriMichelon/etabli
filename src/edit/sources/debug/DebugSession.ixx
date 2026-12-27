export module etabli.edit.sources.debug_session;

import std;
import etabli.edit.sources.debug_output_directory;
import etabli.edit.sources.debugger;
import etabli.edit.term.session;

export namespace etabli::edit {

    class DebugSession {
    public:
        enum class State { STARTING, RUNNING, STOPPED, TERMINATED };

        struct Breakpoint {
            std::filesystem::path file;
            std::size_t line{0};
        };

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

        DebugSession(
            const std::shared_ptr<Debugger> &debugger,
            const std::string &debuggerExecutable,
            const std::filesystem::path &target,
            const std::string &commandLineParams = {});

        virtual ~DebugSession();

        DebugSession(const DebugSession &) = delete;
        DebugSession &operator=(const DebugSession &) = delete;

        const auto &getTerminalSession() const { return terminal; }

        virtual void launch(const std::vector<Breakpoint> &breakpoints);

        virtual void setBreakpoint(
            const std::filesystem::path &file,
            std::size_t line,
            bool enabled);

        virtual void evaluate(
            const std::string &expression,
            const EvaluationCallback &callback);
        virtual void dereference(
            const std::string &expression,
            const std::function<void(std::optional<Variable>)> &callback);

        virtual void resume();
        virtual void pause();
        virtual void stepInto();
        virtual void stepOver();
        virtual void stepOut();
        virtual void selectFrame(std::size_t index);
        virtual void selectThread(const std::string &id);
        virtual void stop();

        void setOnLocation(const LocationCallback &callback) { onLocation = callback; }

        void setOnExecutionLocation(const LocationCallback &callback) { onExecutionLocation = callback; }

        void setOnState(const StateCallback &callback) { onState = callback; }

        void setOnStack(const StackCallback &callback) { onStack = callback; }

        void setOnVariables(const VariablesCallback &callback) { onVariables = callback; }

        void setOnThreads(const ThreadsCallback &callback) { onThreads = callback; }

        bool isStopped() const { return stopped; }

        virtual std::string readOutput();

    protected:
        std::shared_ptr<TerminalSession> terminal;
        bool stopped{false};
        LocationCallback onLocation;
        LocationCallback onExecutionLocation;
        StateCallback onState;
        StackCallback onStack;
        ThreadsCallback onThreads;
        VariablesCallback onVariables;
        void setState(State state) const;

    private:
        struct Command {
            std::string text;
            std::function<void(const std::string &output)> callback;
            bool resumes{false};
            bool stackTrace{false};
            bool reportsLocation{false};
            bool reportsExecutionLocation{false};
        };

        std::shared_ptr<Debugger> debugger;
        std::string commandLineParams;
        std::deque<Command> commands;
        std::optional<Command> active;
        std::string output;
        bool ready{false};
        bool stopRefreshRequested{false};
        std::unique_ptr<DebugOutputDirectory> outputDirectory;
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
