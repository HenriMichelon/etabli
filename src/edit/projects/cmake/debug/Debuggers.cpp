module etabli.edit.projects.cmake.debug.debuggers;

import std;
import etabli.edit.projects.cmake.debug.debugger;

namespace etabli::edit {
    std::vector<std::shared_ptr<Debugger>> &Debuggers::registry() {
        static auto debuggers = std::vector<std::shared_ptr<Debugger>>{};
        return debuggers;
    }

    void Debuggers::add(const std::shared_ptr<Debugger> &debugger) {
        if (debugger == nullptr) {
            return;
        }
        remove(debugger->getName());
        registry().push_back(debugger);
    }

    void Debuggers::remove(const std::string &name) {
        std::erase_if(registry(), [&name](const auto &debugger) { return debugger->getName() == name; });
    }

    std::shared_ptr<Debugger> Debuggers::byName(const std::string &name) {
        const auto found = std::ranges::find_if(registry(), [&name](const auto &debugger) {
            return debugger->getName() == name;
        });
        return found == registry().end() ? nullptr : *found;
    }

    std::vector<std::string> Debuggers::names() {
        auto result = std::vector<std::string>{};
        result.reserve(registry().size());
        for (const auto &debugger : registry()) {
            result.push_back(debugger->getName());
        }
        return result;
    }

}
