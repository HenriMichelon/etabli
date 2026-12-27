module etabli.edit.projects.cmake.debug.debugger_defaults;

import std;
import etabli.edit.projects.cmake.debug.debuggers;
import etabli.edit.projects.cmake.debug.debugger_gdb;
import etabli.edit.projects.cmake.debug.debugger_lldb;

namespace etabli::edit {

    void registerDefaultDebuggers() {
        [[maybe_unused]] static const auto registered = [] {
            Debuggers::add(std::make_shared<GdbDebugger>());
            Debuggers::add(std::make_shared<LldbDebugger>());
            return true;
        }();
    }

}
