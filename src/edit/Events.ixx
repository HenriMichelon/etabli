export module etabli.edit.events;

import std;
import etabli.event_manager;
import etabli.log;

export namespace etabli::edit {
    struct LogMessage {
        LogLevel level;
        std::string text;
    };

    inline constexpr Event<LogMessage> LOG_MESSAGE;
    inline constexpr Event<> TOGGLE_BOTTOM_PANEL;
    inline constexpr Event<std::filesystem::path> OPEN_SOURCE_FILE;
    inline constexpr Event<std::filesystem::path> CLOSE_SOURCE_TAB;
}
