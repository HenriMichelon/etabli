export module etabli.edit.sources.debug_types;

import std;

export namespace etabli::edit {
    struct DebugVariable {
        std::string name;
        std::string value;
        std::vector<DebugVariable> children;
        std::optional<std::string> expansion;
    };

    struct DebugThread {
        std::string id;
        std::string description;
        bool current{false};
    };
}
