export module etabli.app.keymap;

import std;
import etabli.ui.key_chord;
import etabli.window_event;

export namespace etabli {
    enum class ShortcutContext { APPLICATIONS, FILES, FILE_SELECTION, WINDOWS, CONTROLS, NAME_INPUT, LOCATION_INPUT };
    enum class ShortcutCommand {
        NONE,
        LAUNCH,
        REFRESH,
        BACK,
        FORWARD,
        PARENT,
        OPEN,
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
        CONFIRM_LOCATION
    };
    enum class ShortcutUpdate { SAVED, CONFLICT, SAVE_FAILED };

    struct ShortcutEntry {
        ShortcutContext context;
        ShortcutCommand command;
        const char *id;
        const char *label;
        KeyChord defaultChord;
        std::optional<KeyChord> chord{defaultChord};
    };

    class Keymap {
    public:
        Keymap();
        static Keymap &instance();
        std::span<const ShortcutEntry> getEntries() const { return entries; }
        ShortcutCommand match(
            ShortcutContext context,
            const Key &key) const;
        ShortcutUpdate setChord(
            std::size_t index,
            std::optional<KeyChord> chord);
        bool reset();

    private:
        std::vector<ShortcutEntry> entries;

        bool save(std::vector<ShortcutEntry> updated);
    };
}
