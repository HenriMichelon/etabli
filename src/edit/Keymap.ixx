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

    enum class ShortcutContext {
        SOURCE,
        LOG,
        SOURCE_SEARCH,
        SEARCH_DIALOG,
        TAB_NAVIGATION,
    };

    enum class ShortcutCommand {
        NONE,
        SELECT_ALL,
        COPY,
        CUT,
        PASTE,
        REDO,
        DUPLICATE_DOWN,
        DUPLICATE_UP,
        MOVE_UP,
        MOVE_DOWN,
        INSERT_LINE_ABOVE,
        TOGGLE_COMMENT,
        COMPLETE,
        SIGNATURE,
        DEFINITION,
        REFERENCES,
        RENAME,
        FORMAT,
        DOCUMENT_SYMBOLS,
        WORKSPACE_SYMBOLS,
        DISMISS,
        LEFT,
        RIGHT,
        UP,
        DOWN,
        PAGE_UP,
        PAGE_DOWN,
        PREVIOUS_TAB,
        NEXT_TAB,
        HOME,
        END,
        ENTER,
        TAB,
        BACKSPACE,
        DELETE,
        FIND_SOURCE,
        REPLACE_SOURCE,
        SAVE_SOURCE,
        CLOSE_ACTIVE_SOURCE,
        SEARCH_TEXT,
        SEARCH_SYMBOLS,
        SEARCH_FILES,
    };

    struct Keymap {
        static ShortcutCommand match(
            ShortcutContext context,
            const Key &key);

        KeymapBinding QUIT;
        KeymapBinding TOGGLE_BOTTOM_PANEL;
        KeymapBinding RUN_PROJECT;
        KeymapBinding DEBUG_PROJECT;
        KeymapBinding BUILD_PROJECT;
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
