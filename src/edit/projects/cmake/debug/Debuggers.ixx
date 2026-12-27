export module etabli.edit.projects.cmake.debug.debuggers;

import std;
import etabli.edit.projects.cmake.debug.debugger;

export namespace etabli::edit {
    class Debuggers {
    public:
        static void add(const std::shared_ptr<Debugger> &debugger);

        static void remove(const std::string &name);

        static std::shared_ptr<Debugger> byName(const std::string &name);

        static std::vector<std::string> names();

        static const std::vector<std::shared_ptr<Debugger>> &getAll() { return registry(); }

    private:
        static std::vector<std::shared_ptr<Debugger>> &registry();
    };
}
