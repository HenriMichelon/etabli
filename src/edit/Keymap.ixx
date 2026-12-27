export module etabli.edit.keymap;

import std;
import etabli.event_subscriptions;
import etabli.native_window;
import etabli.types;
import etabli.window_event;

export namespace etabli::edit {
    struct KeymapBinding {
        std::function<void()> action;
        std::string labelKey;
        std::variant<KeyCode, char32_t> key;
        KeyModifiers modifiers{};

        bool matches(const Key &input) const;
        std::string shortcut() const;
    };

    struct Keymap {
        KeymapBinding QUIT;
        KeymapBinding TOGGLE_BOTTOM_PANEL;
        KeymapBinding SAVE_SOURCE;
        KeymapBinding UNDO;
        KeymapBinding FIND_SOURCE;
        KeymapBinding SEARCH_TEXT;
        KeymapBinding SEARCH_SYMBOLS;
        KeymapBinding SEARCH_FILES;
        KeymapBinding REPLACE_SOURCE;
        KeymapBinding CLOSE_ACTIVE_SOURCE;

        Keymap(
            unique_id windowId,
            std::function<void()> requestQuit);
    };

    class KeymapManager {
    public:
        KeymapManager(
            NativeWindow &window,
            std::function<void()> requestQuit);

        const Keymap &getKeyMap() const { return keymap; }

    private:
        Keymap keymap;
        std::unordered_set<KeyCode> pressedKeys;
        EventSubscriptions subscriptions;

        void onKeyPressed(const Key &key);
    };
}
