export module etabli.edit.sources.debugger;

import std;

export namespace etabli::edit {

    struct DebugVariable {
        std::string name;
        std::string value;
        std::vector<DebugVariable> children;

        static DebugVariable parse(
            const std::string &name,
            const std::string &value);
        bool isPointer() const;
    };

    struct DebugThread {
        std::string id;
        std::string description;
        bool current{false};
    };

    class Debugger {
    public:
        virtual ~Debugger() = default;

        virtual const std::string &getName() const = 0;

        virtual const std::string &getDefaultExecutable() const = 0;

        virtual std::vector<std::string> command(
            const std::string &executable,
            const std::filesystem::path &target) const = 0;

        virtual const std::string &prompt() const = 0;

        virtual std::vector<std::string> setupCommands() const = 0;

        virtual std::string setBreakpointCommand(
            const std::filesystem::path &file,
            std::size_t line) const = 0;

        virtual std::string removeBreakpointCommand(
            const std::filesystem::path &file,
            std::size_t line) const = 0;

        virtual std::string runCommand(
            const std::filesystem::path &outputFile,
            const std::string &params = {}) const = 0;

        virtual std::string continueCommand() const = 0;

        virtual std::string stepIntoCommand() const = 0;

        virtual std::string stepOverCommand() const = 0;

        virtual std::string stepOutCommand() const = 0;

        virtual std::string threadsCommand() const = 0;
        virtual std::string selectThreadCommand(const std::string &id) const = 0;
        static std::vector<DebugThread> threads(const std::string &output);

        virtual std::string stackTraceCommand() const = 0;

        virtual std::string selectFrameCommand(std::size_t index) const = 0;

        virtual std::vector<std::string> variableCommands() const = 0;

        virtual std::vector<DebugVariable> variables(const std::string &output) const = 0;

        virtual std::string evaluateCommand(const std::string &expression) const = 0;

        virtual std::string dereferenceCommand(const std::string &expression) const {
            return evaluateCommand("*(" + expression + ")");
        }

        virtual std::string evaluationValue(
            const std::string &expression,
            const std::string &output) const;

    protected:
        static std::vector<DebugVariable> parseVariables(
            const std::string &output,
            const std::function<std::optional<DebugVariable>(const std::string &)> &parseLine);
    };

}
