export module etabli.app.keymap;

import std;
import etabli.ui.key_chord;
import etabli.window_event;

export namespace etabli {
    enum class ShortcutContext {
        APPLICATIONS,
        FILES,
        FILE_SELECTION,
        WINDOWS,
        CONTROLS,
        NAME_INPUT,
        LOCATION_INPUT,
        DESKTOP
    };
    enum class ShortcutCommand {
        NONE,
        LAUNCH,
        REFRESH,
        BACK,
        FORWARD,
        PARENT,
        OPEN,
        OPEN_IN_CURRENT_WINDOW,
        COPY,
        CUT,
        PASTE,
        NEW_FOLDER,
        RENAME,
        TRASH,
        CLOSE_WINDOW,
        ACTIVATE_CONTROL,
        CONFIRM_NAME,
        CANCEL_NAME,
        CONFIRM_LOCATION,
        SCREENSHOT,
        SHOW_DESKTOP,
#ifdef _WIN32
        SNAP_WINDOW_LEFT,
        SNAP_WINDOW_RIGHT,
        MAXIMIZE_WINDOW,
        MINIMIZE_WINDOW,
        FULLSCREEN_WINDOW,
#endif
        TOGGLE_HIDDEN_FILES
    };
    enum class ShortcutUpdate { SAVED, CONFLICT, SAVE_FAILED };

    struct ClickChord {
        KeyModifiers modifiers;
    };

    using ShortcutBinding = std::variant<KeyChord, ClickChord>;

    struct ShortcutEntry {
        ShortcutContext context;
        ShortcutCommand command;
        const char *id;
        const char *label;
        ShortcutBinding defaultBinding;
        std::optional<ShortcutBinding> binding{defaultBinding};
    };

    class Keymap {
    public:
        Keymap();
        static Keymap &instance();
        std::span<const ShortcutEntry> getEntries() const { return entries; }
        ShortcutCommand match(
            ShortcutContext context,
            const Key &key) const;
        ShortcutCommand matchClick(
            ShortcutContext context,
            const KeyModifiers &modifiers) const;
        ShortcutUpdate setBinding(
            std::size_t index,
            std::optional<ShortcutBinding> binding);
        bool reset();

    private:
        std::vector<ShortcutEntry> entries;

        bool save(std::vector<ShortcutEntry> updated);
    };
}
