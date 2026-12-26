export module etabli.edit.events;

import std;
import etabli.edit.sources.text_position;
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
    inline constexpr Event<> SAVE_SOURCE;
    inline constexpr Event<> FIND_SOURCE;
    inline constexpr Event<> REPLACE_SOURCE;
    inline constexpr Event<> CLOSE_ACTIVE_SOURCE;
    inline constexpr Event<std::optional<TextPosition>> SOURCE_CARET_MOVED;
}
