export module etabli.edit.log_event;

import std;
import etabli.event_manager;
import etabli.log;

export namespace etabli::edit {
    struct LogMessage {
        LogLevel level;
        std::string text;
    };

    inline constexpr Event<LogMessage> LOG_MESSAGE;
}
