module etabli.app.keymap;

import std;
import etabli.json;
import etabli.preferences_store;
import etabli.ui.key_chord;
import etabli.window_event;

namespace etabli {
    namespace {
        constexpr ShortcutEntry defaults[]{
            {ShortcutContext::DESKTOP, ShortcutCommand::QUIT, "quit", "etabli_quit", {KeyCode::escape}},
            {ShortcutContext::APPLICATIONS, ShortcutCommand::LAUNCH, "launch", "etabli_open", {KeyCode::enter}},
            {ShortcutContext::FILES, ShortcutCommand::REFRESH, "refresh", "etabli_refresh", {KeyCode::f5}},
            {ShortcutContext::FILES, ShortcutCommand::BACK, "back", "etabli_back", {KeyCode::left, {.alt = true}}},
            {ShortcutContext::FILES,
             ShortcutCommand::FORWARD,
             "forward",
             "etabli_forward",
             {KeyCode::right, {.alt = true}}},
            {ShortcutContext::FILES, ShortcutCommand::PARENT, "parent", "etabli_parent", {KeyCode::up, {.alt = true}}},
            {ShortcutContext::FILE_SELECTION, ShortcutCommand::OPEN, "open", "etabli_open", {KeyCode::enter}},
            {ShortcutContext::FILE_SELECTION, ShortcutCommand::COPY, "copy", "etabli_copy", {U'C', {.ctrl = true}}},
            {ShortcutContext::FILE_SELECTION, ShortcutCommand::CUT, "cut", "etabli_cut", {U'X', {.ctrl = true}}},
            {ShortcutContext::FILE_SELECTION, ShortcutCommand::PASTE, "paste", "etabli_paste", {U'V', {.ctrl = true}}},
            {ShortcutContext::FILE_SELECTION,
             ShortcutCommand::NEW_FOLDER,
             "new_folder",
             "etabli_new_folder",
             {KeyCode::insert}},
            {ShortcutContext::FILE_SELECTION, ShortcutCommand::RENAME, "rename", "etabli_rename", {KeyCode::f2}},
            {ShortcutContext::FILE_SELECTION, ShortcutCommand::TRASH, "trash", "etabli_trash", {KeyCode::deleteKey}},
        };

        bool applies(
            ShortcutContext entry,
            ShortcutContext active) {
            return entry == active || (entry == ShortcutContext::FILES && active == ShortcutContext::FILE_SELECTION);
        }
    }

    Keymap::Keymap()
        : entries{
              std::begin(defaults),
              std::end(defaults)} {
        try {
            const auto document = PreferencesStore{"etabli", "keymap.json"}.load();
            const auto root = document.getRoot();
            for (auto &entry : entries) {
                const auto value = root[entry.id];
                if (value.isString()) {
                    const auto encoded = value.getString();
                    if (encoded.empty()) {
                        entry.chord.reset();
                    } else if (const auto chord = decodeChord(encoded)) {
                        entry.chord = chord;
                    }
                }
            }
        } catch (const std::exception &) {
        }
    }

    Keymap &Keymap::instance() {
        static Keymap keymap;
        return keymap;
    }

    ShortcutCommand Keymap::match(
        ShortcutContext context,
        const Key &key) const {
        auto input = key;
        if (input.code == KeyCode::keypadEnter) {
            input.code = KeyCode::enter;
        }
        for (const auto &entry : entries) {
            if (applies(entry.context, context) && entry.chord && entry.chord->matches(input)) {
                return entry.command;
            }
        }
        return ShortcutCommand::NONE;
    }

    ShortcutUpdate Keymap::setChord(
        std::size_t index,
        std::optional<KeyChord> chord) {
        const auto &selected = entries.at(index);
        if (chord) {
            for (const auto &entry : entries) {
                if (&entry != &selected && entry.chord &&
                    (applies(entry.context, selected.context) || applies(selected.context, entry.context)) &&
                    encodeChord(entry.chord) == encodeChord(chord)) {
                    return ShortcutUpdate::CONFLICT;
                }
            }
        }
        auto updated = entries;
        updated[index].chord = chord;
        return save(std::move(updated)) ? ShortcutUpdate::SAVED : ShortcutUpdate::SAVE_FAILED;
    }

    bool Keymap::reset() { return save({std::begin(defaults), std::end(defaults)}); }

    bool Keymap::save(std::vector<ShortcutEntry> updated) {
        try {
            const PreferencesStore store{"etabli", "keymap.json"};
            const auto document = store.load();
            const auto root = document.getRoot();
            for (const auto &entry : updated) {
                root.set(entry.id, encodeChord(entry.chord));
            }
            store.save(document);
            entries = std::move(updated);
            return true;
        } catch (const std::exception &) {
            return false;
        }
    }
}
