module etabli.edit.sources.debugger_defaults;

import std;
import etabli.edit.sources.debuggers;
import etabli.edit.sources.debugger_gdb;
import etabli.edit.sources.debugger_lldb;

namespace etabli::edit {

    void registerDefaultDebuggers() {
        [[maybe_unused]] static const auto registered = [] {
            Debuggers::add(std::make_shared<GdbDebugger>());
            Debuggers::add(std::make_shared<LldbDebugger>());
            return true;
        }();
    }

}
