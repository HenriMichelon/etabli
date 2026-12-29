export module etabli.app.keymap;

import std;
import etabli.ui.key_chord;
import etabli.window_event;

export namespace etabli {
    enum class ShortcutContext { DESKTOP, APPLICATIONS, FILES, FILE_SELECTION };
    enum class ShortcutCommand {
        NONE,
        QUIT,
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
        TRASH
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
