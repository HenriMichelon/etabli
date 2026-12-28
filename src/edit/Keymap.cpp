module etabli.edit.keymap;

import std;
import etabli.context;
import etabli.edit.events;
import etabli.edit.preferences;
import etabli.event_manager;
import etabli.event_subscriptions;
import etabli.native_window;
import etabli.types;
import etabli.window_event;

namespace etabli::edit {
    namespace {
        char32_t upperAscii(const char32_t symbol) {
            return symbol >= U'a' && symbol <= U'z' ? symbol - U'a' + U'A' : symbol;
        }

        bool matchesChord(
            const std::variant<
                KeyCode,
                char32_t> &key,
            const KeyModifiers &modifiers,
            const Key &input) {
            const auto &actual = input.modifiers;
            if (actual.ctrl != modifiers.ctrl || actual.shift != modifiers.shift || actual.alt != modifiers.alt ||
                actual.super != modifiers.super) {
                return false;
            }
            if (const auto code = std::get_if<KeyCode>(&key)) {
                return input.code == *code;
            }
            return upperAscii(input.symbol) == upperAscii(std::get<char32_t>(key));
        }

        struct Shortcut {
            ShortcutCommand command;
            KeyChord chord;
        };

        constexpr KeyChord findSourceChord{U'f', {.ctrl = true}};
        constexpr KeyChord replaceSourceChord{U'h', {.ctrl = true}};
        constexpr KeyChord saveSourceChord{U's', {.ctrl = true}};
        constexpr KeyChord closeActiveSourceChord{U'w', {.ctrl = true}};
        constexpr KeyChord searchTextChord{U'p', {.ctrl = true, .alt = true}};
        constexpr KeyChord searchSymbolsChord{U'p', {.ctrl = true}};
        constexpr KeyChord searchFilesChord{U'p', {.ctrl = true, .shift = true}};

        constexpr auto spaceKey = static_cast<KeyCode>(57);
        constexpr auto f2Key = static_cast<KeyCode>(60);
        constexpr auto f12Key = static_cast<KeyCode>(88);
        constexpr auto slashKey = static_cast<KeyCode>(53);

        constexpr Shortcut globalShortcuts[]{
            {ShortcutCommand::QUIT, {U'q', {.ctrl = true}}},
            {ShortcutCommand::TOGGLE_BOTTOM_PANEL, {KeyCode::escape, {.shift = true}}},
            {ShortcutCommand::RUN_PROJECT, {KeyCode::f5}},
            {ShortcutCommand::DEBUG_PROJECT, {KeyCode::f6}},
            {ShortcutCommand::BUILD_PROJECT, {KeyCode::f7}},
            {ShortcutCommand::SAVE_SOURCE, saveSourceChord},
            {ShortcutCommand::UNDO, {U'z', {.ctrl = true}}},
            {ShortcutCommand::FIND_SOURCE, findSourceChord},
            {ShortcutCommand::REPLACE_SOURCE, replaceSourceChord},
            {ShortcutCommand::CLOSE_ACTIVE_SOURCE, closeActiveSourceChord},
            {ShortcutCommand::SEARCH_TEXT, searchTextChord},
            {ShortcutCommand::SEARCH_SYMBOLS, searchSymbolsChord},
            {ShortcutCommand::SEARCH_FILES, searchFilesChord},
        };

        constexpr Shortcut sourceShortcuts[]{
            {ShortcutCommand::SELECT_ALL, {U'a', {.ctrl = true}}},
            {ShortcutCommand::COPY, {U'c', {.ctrl = true}}},
            {ShortcutCommand::CUT, {U'x', {.ctrl = true}}},
            {ShortcutCommand::PASTE, {U'v', {.ctrl = true}}},
            {ShortcutCommand::REDO, {U'y', {.ctrl = true}}},
            {ShortcutCommand::REDO, {U'z', {.ctrl = true, .shift = true}}},
            {ShortcutCommand::DUPLICATE_DOWN, {U'd', {.ctrl = true}}},
            {ShortcutCommand::DUPLICATE_UP, {U'd', {.ctrl = true, .shift = true}}},
            {ShortcutCommand::MOVE_UP, {KeyCode::up, {.alt = true}}},
            {ShortcutCommand::MOVE_DOWN, {KeyCode::down, {.alt = true}}},
            {ShortcutCommand::INSERT_LINE_ABOVE, {KeyCode::enter, {.ctrl = true}}},
            {ShortcutCommand::INSERT_LINE_ABOVE, {KeyCode::keypadEnter, {.ctrl = true}}},
            {ShortcutCommand::TOGGLE_COMMENT, {U'/', {.ctrl = true}}},
            {ShortcutCommand::TOGGLE_COMMENT, {U'/', {.ctrl = true, .shift = true}}},
            {ShortcutCommand::TOGGLE_COMMENT, {slashKey, {.ctrl = true}}},
            {ShortcutCommand::COMPLETE, {spaceKey, {.ctrl = true}}},
            {ShortcutCommand::SIGNATURE, {spaceKey, {.ctrl = true, .shift = true}}},
            {ShortcutCommand::DEFINITION, {f12Key, {}}},
            {ShortcutCommand::REFERENCES, {f12Key, {.shift = true}}},
            {ShortcutCommand::RENAME, {f2Key, {}}},
            {ShortcutCommand::FORMAT, {U'f', {.shift = true, .alt = true}}},
            {ShortcutCommand::DOCUMENT_SYMBOLS, {U'o', {.ctrl = true, .shift = true}}},
            {ShortcutCommand::WORKSPACE_SYMBOLS, {U't', {.ctrl = true}}},
            {ShortcutCommand::DISMISS, {KeyCode::escape, {}}},
            {ShortcutCommand::LEFT, {KeyCode::left, {}}},
            {ShortcutCommand::LEFT, {KeyCode::left, {.shift = true}}},
            {ShortcutCommand::LEFT, {KeyCode::left, {.ctrl = true}}},
            {ShortcutCommand::LEFT, {KeyCode::left, {.ctrl = true, .shift = true}}},
            {ShortcutCommand::RIGHT, {KeyCode::right, {}}},
            {ShortcutCommand::RIGHT, {KeyCode::right, {.shift = true}}},
            {ShortcutCommand::RIGHT, {KeyCode::right, {.ctrl = true}}},
            {ShortcutCommand::RIGHT, {KeyCode::right, {.ctrl = true, .shift = true}}},
            {ShortcutCommand::UP, {KeyCode::up, {}}},
            {ShortcutCommand::UP, {KeyCode::up, {.shift = true}}},
            {ShortcutCommand::UP, {KeyCode::up, {.ctrl = true}}},
            {ShortcutCommand::UP, {KeyCode::up, {.ctrl = true, .shift = true}}},
            {ShortcutCommand::DOWN, {KeyCode::down, {}}},
            {ShortcutCommand::DOWN, {KeyCode::down, {.shift = true}}},
            {ShortcutCommand::DOWN, {KeyCode::down, {.ctrl = true}}},
            {ShortcutCommand::DOWN, {KeyCode::down, {.ctrl = true, .shift = true}}},
            {ShortcutCommand::PAGE_UP, {KeyCode::pageUp, {}}},
            {ShortcutCommand::PAGE_UP, {KeyCode::pageUp, {.shift = true}}},
            {ShortcutCommand::PAGE_DOWN, {KeyCode::pageDown, {}}},
            {ShortcutCommand::PAGE_DOWN, {KeyCode::pageDown, {.shift = true}}},
            {ShortcutCommand::HOME, {KeyCode::home, {}}},
            {ShortcutCommand::HOME, {KeyCode::home, {.shift = true}}},
            {ShortcutCommand::HOME, {KeyCode::home, {.ctrl = true}}},
            {ShortcutCommand::HOME, {KeyCode::home, {.ctrl = true, .shift = true}}},
            {ShortcutCommand::END, {KeyCode::end, {}}},
            {ShortcutCommand::END, {KeyCode::end, {.shift = true}}},
            {ShortcutCommand::END, {KeyCode::end, {.ctrl = true}}},
            {ShortcutCommand::END, {KeyCode::end, {.ctrl = true, .shift = true}}},
            {ShortcutCommand::ENTER, {KeyCode::enter, {}}},
            {ShortcutCommand::ENTER, {KeyCode::enter, {.shift = true}}},
            {ShortcutCommand::ENTER, {KeyCode::keypadEnter, {}}},
            {ShortcutCommand::ENTER, {KeyCode::keypadEnter, {.shift = true}}},
            {ShortcutCommand::TAB, {KeyCode::tab, {}}},
            {ShortcutCommand::TAB, {KeyCode::tab, {.shift = true}}},
            {ShortcutCommand::BACKSPACE, {KeyCode::backspace, {}}},
            {ShortcutCommand::BACKSPACE, {KeyCode::backspace, {.shift = true}}},
            {ShortcutCommand::BACKSPACE, {KeyCode::backspace, {.ctrl = true}}},
            {ShortcutCommand::BACKSPACE, {KeyCode::backspace, {.ctrl = true, .shift = true}}},
            {ShortcutCommand::DELETE, {KeyCode::deleteKey, {}}},
            {ShortcutCommand::DELETE, {KeyCode::deleteKey, {.shift = true}}},
            {ShortcutCommand::DELETE, {KeyCode::deleteKey, {.ctrl = true}}},
            {ShortcutCommand::DELETE, {KeyCode::deleteKey, {.ctrl = true, .shift = true}}},
        };

        constexpr Shortcut logShortcuts[]{
            {ShortcutCommand::COPY, {U'c', {.ctrl = true}}},
        };

        constexpr Shortcut sourceSearchShortcuts[]{
            {ShortcutCommand::DISMISS, {KeyCode::escape, {}}},
            {ShortcutCommand::ENTER, {KeyCode::enter, {}}},
            {ShortcutCommand::ENTER, {KeyCode::enter, {.shift = true}}},
            {ShortcutCommand::ENTER, {KeyCode::keypadEnter, {}}},
            {ShortcutCommand::ENTER, {KeyCode::keypadEnter, {.shift = true}}},
            {ShortcutCommand::FIND_SOURCE, findSourceChord},
            {ShortcutCommand::REPLACE_SOURCE, replaceSourceChord},
            {ShortcutCommand::SAVE_SOURCE, saveSourceChord},
            {ShortcutCommand::CLOSE_ACTIVE_SOURCE, closeActiveSourceChord},
        };

        constexpr Shortcut searchDialogShortcuts[]{
            {ShortcutCommand::DISMISS, {KeyCode::escape, {}}},
            {ShortcutCommand::ENTER, {KeyCode::enter, {}}},
            {ShortcutCommand::ENTER, {KeyCode::enter, {.shift = true}}},
            {ShortcutCommand::ENTER, {KeyCode::keypadEnter, {}}},
            {ShortcutCommand::ENTER, {KeyCode::keypadEnter, {.shift = true}}},
            {ShortcutCommand::TAB, {KeyCode::tab, {}}},
            {ShortcutCommand::TAB, {KeyCode::tab, {.shift = true}}},
            {ShortcutCommand::UP, {KeyCode::up, {}}},
            {ShortcutCommand::DOWN, {KeyCode::down, {}}},
            {ShortcutCommand::PAGE_UP, {KeyCode::pageUp, {}}},
            {ShortcutCommand::PAGE_DOWN, {KeyCode::pageDown, {}}},
            {ShortcutCommand::SEARCH_TEXT, searchTextChord},
            {ShortcutCommand::SEARCH_SYMBOLS, searchSymbolsChord},
            {ShortcutCommand::SEARCH_FILES, searchFilesChord},
        };

        constexpr Shortcut tabNavigationShortcuts[]{
            {ShortcutCommand::PREVIOUS_TAB, {KeyCode::pageUp, {.ctrl = true}}},
            {ShortcutCommand::NEXT_TAB, {KeyCode::pageDown, {.ctrl = true}}},
        };

        std::span<const Shortcut> shortcuts(const ShortcutContext context) {
            switch (context) {
            case ShortcutContext::GLOBAL:
                return globalShortcuts;
            case ShortcutContext::SOURCE:
                return sourceShortcuts;
            case ShortcutContext::LOG:
                return logShortcuts;
            case ShortcutContext::SOURCE_SEARCH:
                return sourceSearchShortcuts;
            case ShortcutContext::SEARCH_DIALOG:
                return searchDialogShortcuts;
            case ShortcutContext::TAB_NAVIGATION:
                return tabNavigationShortcuts;
            }
            return {};
        }
        constexpr std::array contexts{
            std::pair{ShortcutContext::GLOBAL, "global"},
            std::pair{ShortcutContext::SOURCE, "source"},
            std::pair{ShortcutContext::LOG, "log"},
            std::pair{ShortcutContext::SOURCE_SEARCH, "source_search"},
            std::pair{ShortcutContext::SEARCH_DIALOG, "search_dialog"},
            std::pair{ShortcutContext::TAB_NAVIGATION, "tab_navigation"},
        };

        std::string commandLabel(const ShortcutCommand command) {
            switch (command) {
            case ShortcutCommand::QUIT:
                return "menu_quit";
            case ShortcutCommand::TOGGLE_BOTTOM_PANEL:
                return "bottom_panel_collapse";
            case ShortcutCommand::RUN_PROJECT:
                return "toolbar_cmake_run";
            case ShortcutCommand::DEBUG_PROJECT:
                return "toolbar_cmake_debug";
            case ShortcutCommand::BUILD_PROJECT:
                return "toolbar_cmake_build";
            case ShortcutCommand::UNDO:
                return "source_undo";
            case ShortcutCommand::SELECT_ALL:
                return "keymap_select_all";
            case ShortcutCommand::COPY:
                return "keymap_copy";
            case ShortcutCommand::CUT:
                return "keymap_cut";
            case ShortcutCommand::PASTE:
                return "keymap_paste";
            case ShortcutCommand::REDO:
                return "keymap_redo";
            case ShortcutCommand::DUPLICATE_DOWN:
                return "keymap_duplicate_down";
            case ShortcutCommand::DUPLICATE_UP:
                return "keymap_duplicate_up";
            case ShortcutCommand::MOVE_UP:
                return "keymap_move_up";
            case ShortcutCommand::MOVE_DOWN:
                return "keymap_move_down";
            case ShortcutCommand::INSERT_LINE_ABOVE:
                return "keymap_insert_line_above";
            case ShortcutCommand::TOGGLE_COMMENT:
                return "keymap_toggle_comment";
            case ShortcutCommand::COMPLETE:
                return "keymap_complete";
            case ShortcutCommand::SIGNATURE:
                return "keymap_signature";
            case ShortcutCommand::DEFINITION:
                return "keymap_definition";
            case ShortcutCommand::REFERENCES:
                return "keymap_references";
            case ShortcutCommand::RENAME:
                return "keymap_rename";
            case ShortcutCommand::FORMAT:
                return "keymap_format";
            case ShortcutCommand::DOCUMENT_SYMBOLS:
                return "keymap_document_symbols";
            case ShortcutCommand::WORKSPACE_SYMBOLS:
                return "keymap_workspace_symbols";
            case ShortcutCommand::DISMISS:
                return "keymap_dismiss";
            case ShortcutCommand::LEFT:
                return "keymap_left";
            case ShortcutCommand::RIGHT:
                return "keymap_right";
            case ShortcutCommand::UP:
                return "keymap_up";
            case ShortcutCommand::DOWN:
                return "keymap_down";
            case ShortcutCommand::PAGE_UP:
                return "keymap_page_up";
            case ShortcutCommand::PAGE_DOWN:
                return "keymap_page_down";
            case ShortcutCommand::PREVIOUS_TAB:
                return "keymap_previous_tab";
            case ShortcutCommand::NEXT_TAB:
                return "keymap_next_tab";
            case ShortcutCommand::HOME:
                return "keymap_home";
            case ShortcutCommand::END:
                return "keymap_end";
            case ShortcutCommand::ENTER:
                return "keymap_enter";
            case ShortcutCommand::TAB:
                return "keymap_tab";
            case ShortcutCommand::BACKSPACE:
                return "keymap_backspace";
            case ShortcutCommand::DELETE:
                return "keymap_delete";
            case ShortcutCommand::FIND_SOURCE:
                return "source_search_find";
            case ShortcutCommand::REPLACE_SOURCE:
                return "source_search_replace";
            case ShortcutCommand::SAVE_SOURCE:
                return "source_save";
            case ShortcutCommand::CLOSE_ACTIVE_SOURCE:
                return "source_close";
            case ShortcutCommand::SEARCH_TEXT:
                return "search_menu_text";
            case ShortcutCommand::SEARCH_SYMBOLS:
                return "search_tab_symbols";
            case ShortcutCommand::SEARCH_FILES:
                return "search_tab_files";
            case ShortcutCommand::NONE:
                return {};
            }
            return {};
        }

        unsigned modifierMask(const KeyModifiers &modifiers) {
            return static_cast<unsigned>(modifiers.ctrl) | (static_cast<unsigned>(modifiers.shift) << 1) |
                   (static_cast<unsigned>(modifiers.alt) << 2) | (static_cast<unsigned>(modifiers.super) << 3);
        }

        std::optional<KeyChord> decodeChord(const std::string &value) {
            if (value.size() < 4 || (value[0] != 's' && value[0] != 'k') || value[1] < 'A' || value[1] > 'P' ||
                value[2] != ':') {
                return {};
            }
            unsigned code{};
            const auto end = value.data() + value.size();
            const auto parsed = std::from_chars(value.data() + 3, end, code);
            if (parsed.ec != std::errc{} || parsed.ptr != end || code == 0 ||
                (value[0] == 's' && (code > 0x10ffff || (code >= 0xd800 && code <= 0xdfff)))) {
                return {};
            }
            const auto mask = value[1] - 'A';
            KeyChord chord{
                static_cast<KeyCode>(code),
                {bool(mask & 1), bool(mask & 2), bool(mask & 4), bool(mask & 8)}};
            if (value[0] == 's') {
                chord.key = static_cast<char32_t>(code);
            }
            return chord;
        }

        std::string encodeChord(const std::optional<KeyChord> &chord) {
            if (!chord) {
                return {};
            }
            return std::visit(
                [&chord](const auto key) {
                    const auto type = std::is_same_v<std::remove_cv_t<decltype(key)>, char32_t> ? 's' : 'k';
                    return std::format(
                        "{}{}:{}",
                        type,
                        static_cast<char>('A' + modifierMask(chord->modifiers)),
                        static_cast<unsigned>(key));
                },
                chord->key);
        }

        std::vector<ShortcutEntry> &editableEntries() {
            static auto entries = [] {
                std::vector<ShortcutEntry> result;
                const auto saved = Preferences{}.getKeymapOverrides();
                for (const auto &[context, name] : contexts) {
                    std::map<ShortcutCommand, unsigned> counts;
                    for (const auto &[command, chord] : shortcuts(context)) {
                        if (context != ShortcutContext::GLOBAL &&
                            std::ranges::contains(globalShortcuts, command, &Shortcut::command)) {
                            continue;
                        }
                        auto label = commandLabel(command);
                        auto id = std::format("{}/{}/{}", name, label, ++counts[command]);
                        auto current = std::optional{chord};
                        if (const auto override = saved.find(id); override != saved.end()) {
                            if (override->second.empty()) {
                                current.reset();
                            } else if (const auto decoded = decodeChord(override->second)) {
                                current = decoded;
                            }
                        }
                        result.push_back({context, command, std::move(id), std::move(label), chord, current});
                    }
                }
                return result;
            }();
            return entries;
        }

        bool sameChord(
            const KeyChord &left,
            const KeyChord &right) {
            if (modifierMask(left.modifiers) != modifierMask(right.modifiers)) {
                return false;
            }
            const auto equivalentKey = [](const KeyChord &chord) -> std::variant<KeyCode, char32_t> {
                if (const auto symbol = std::get_if<char32_t>(&chord.key)) {
                    return upperAscii(*symbol);
                }
                if (std::get<KeyCode>(chord.key) == slashKey) {
                    return U'/';
                }
                if (std::get<KeyCode>(chord.key) == spaceKey) {
                    return U' ';
                }
                return chord.key;
            };
            return equivalentKey(left) == equivalentKey(right);
        }

        bool contextsOverlap(
            const ShortcutContext left,
            const ShortcutContext right) {
            if (left == right || left == ShortcutContext::GLOBAL || right == ShortcutContext::GLOBAL) {
                return true;
            }
            const auto sourceArea = [](const ShortcutContext context) {
                return context == ShortcutContext::SOURCE || context == ShortcutContext::SOURCE_SEARCH;
            };
            return (left == ShortcutContext::TAB_NAVIGATION && sourceArea(right)) ||
                   (right == ShortcutContext::TAB_NAVIGATION && sourceArea(left));
        }

        bool saveEntries(const std::vector<ShortcutEntry> &entries) {
            std::map<std::string, std::string> overrides;
            for (const auto &entry : entries) {
                if (!entry.chord || entry.chord->key != entry.defaultChord.key ||
                    modifierMask(entry.chord->modifiers) != modifierMask(entry.defaultChord.modifiers)) {
                    overrides.emplace(entry.id, encodeChord(entry.chord));
                }
            }
            return Preferences{}.setKeymapOverrides(overrides);
        }
    }

    std::span<const ShortcutEntry> Keymap::getEntries() { return editableEntries(); }

    KeymapUpdate Keymap::setChord(
        const std::size_t index,
        const std::optional<KeyChord> chord) {
        auto &entries = editableEntries();
        if (index >= entries.size()) {
            return KeymapUpdate::CONFLICT;
        }
        auto &entry = entries[index];
        if (chord) {
            for (const auto &other : entries) {
                if (&other == &entry || !other.chord ||
                    (other.context == entry.context && other.command == entry.command &&
                     modifierMask(other.defaultChord.modifiers) == modifierMask(entry.defaultChord.modifiers))) {
                    continue;
                }
                if (contextsOverlap(other.context, entry.context) && sameChord(*chord, *other.chord)) {
                    return KeymapUpdate::CONFLICT;
                }
            }
        }
        const auto previous = entry.chord;
        entry.chord = chord;
        if (!saveEntries(entries)) {
            entry.chord = previous;
            return KeymapUpdate::SAVE_FAILED;
        }
        return KeymapUpdate::SAVED;
    }

    bool Keymap::reset() {
        if (!Preferences{}.setKeymapOverrides({})) {
            return false;
        }
        for (auto &entry : editableEntries()) {
            entry.chord = entry.defaultChord;
        }
        return true;
    }

    ShortcutCommand Keymap::match(
        const ShortcutContext context,
        const Key &key,
        Key *original) {
        for (const auto &entry : getEntries()) {
            const auto &chord = entry.chord;
            if (!chord || !chord->matches(key)) {
                continue;
            }
            if (entry.context != context &&
                (entry.context != ShortcutContext::GLOBAL ||
                 !std::ranges::contains(shortcuts(context), entry.command, &Shortcut::command))) {
                continue;
            }
            if (original) {
                *original = key;
                original->modifiers = entry.defaultChord.modifiers;
                if (const auto code = std::get_if<KeyCode>(&entry.defaultChord.key)) {
                    original->code = *code;
                }
            }
            return entry.command;
        }
        return ShortcutCommand::NONE;
    }

    std::optional<KeyChord> KeyChord::fromInput(const Key &input) {
        switch (static_cast<unsigned>(input.code)) {
        case 0:
        case 29:
        case 42:
        case 54:
        case 56:
        case 58:
        case 69:
        case 97:
        case 100:
        case 125:
        case 126:
            return {};
        default:
            break;
        }
        if (input.symbol >= U' ' && input.symbol != U'\x7f') {
            if (!input.modifiers.super && !input.modifiers.ctrl && !input.modifiers.alt) {
                return {};
            }
            return KeyChord{upperAscii(input.symbol), input.modifiers};
        }
        return KeyChord{input.code, input.modifiers};
    }

    bool KeyChord::matches(const Key &input) const { return matchesChord(key, modifiers, input); }

    std::string KeyChord::shortcut() const {
        std::string label;
        if (const auto character = std::get_if<char32_t>(&key)) {
            const auto symbol = upperAscii(*character);
            if (symbol == U' ') {
                label = "Space";
            } else if (symbol >= U'!' && symbol <= U'~') {
                label.push_back(static_cast<char>(symbol));
            } else {
                label = std::format("U+{:04X}", static_cast<unsigned>(symbol));
            }
        } else {
            const auto code = std::get<KeyCode>(key);
            switch (code) {
            case KeyCode::escape:
                label = "Esc";
                break;
            case KeyCode::backspace:
                label = "Backspace";
                break;
            case KeyCode::tab:
                label = "Tab";
                break;
            case KeyCode::enter:
                label = "Enter";
                break;
            case KeyCode::keypadEnter:
                label = "Num Enter";
                break;
            case KeyCode::home:
                label = "Home";
                break;
            case KeyCode::end:
                label = "End";
                break;
            case KeyCode::up:
                label = "Up";
                break;
            case KeyCode::down:
                label = "Down";
                break;
            case KeyCode::left:
                label = "Left";
                break;
            case KeyCode::right:
                label = "Right";
                break;
            case KeyCode::pageUp:
                label = "Page Up";
                break;
            case KeyCode::pageDown:
                label = "Page Down";
                break;
            case KeyCode::insert:
                label = "Insert";
                break;
            case KeyCode::deleteKey:
                label = "Delete";
                break;
            default:
                if (code >= KeyCode::f1 && code <= KeyCode::f10) {
                    label = std::format("F{}", static_cast<unsigned>(code) - static_cast<unsigned>(KeyCode::f1) + 1);
                } else if (code == KeyCode::f11 || code == KeyCode::f12) {
                    label = code == KeyCode::f11 ? "F11" : "F12";
                } else if (code == spaceKey) {
                    label = "Space";
                } else if (code == slashKey) {
                    label = "Slash";
                } else {
                    label = std::format("Key {}", static_cast<unsigned>(code));
                }
                break;
            }
        }
        std::string prefix;
        if (modifiers.ctrl) {
            prefix += "Ctrl+";
        }
        if (modifiers.shift) {
            prefix += "Shift+";
        }
        if (modifiers.alt) {
            prefix += "Alt+";
        }
        if (modifiers.super) {
            prefix += "Super+";
        }
        return prefix + label;
    }

    std::string KeymapBinding::shortcut() const {
        for (const auto &entry : Keymap::getEntries()) {
            if (entry.context == ShortcutContext::GLOBAL && entry.command == command && entry.chord) {
                return entry.chord->shortcut();
            }
        }
        return {};
    }

    Keymap::Keymap(
        const unique_id windowId,
        std::function<void()> requestQuit)
        : QUIT{
              std::move(requestQuit),
              "menu_quit",
              ShortcutCommand::QUIT},
          TOGGLE_BOTTOM_PANEL{
              [windowId] { ctx().events.pushFrom(windowId, edit::TOGGLE_BOTTOM_PANEL); },
              "bottom_panel_collapse",
              ShortcutCommand::TOGGLE_BOTTOM_PANEL},
          RUN_PROJECT{
              [windowId] { ctx().events.pushFrom(windowId, edit::RUN_PROJECT); },
              "toolbar_cmake_run",
              ShortcutCommand::RUN_PROJECT},
          DEBUG_PROJECT{
              [windowId] { ctx().events.pushFrom(windowId, edit::DEBUG_PROJECT); },
              "toolbar_cmake_debug",
              ShortcutCommand::DEBUG_PROJECT},
          BUILD_PROJECT{
              [windowId] { ctx().events.pushFrom(windowId, edit::BUILD_PROJECT); },
              "toolbar_cmake_build",
              ShortcutCommand::BUILD_PROJECT},
          SAVE_SOURCE{
              [windowId] { ctx().events.pushFrom(windowId, edit::SAVE_SOURCE); },
              "source_save",
              ShortcutCommand::SAVE_SOURCE},
          UNDO{
              [windowId] { ctx().events.pushFrom(windowId, edit::UNDO); },
              "source_undo",
              ShortcutCommand::UNDO},
          FIND_SOURCE{
              [windowId] { ctx().events.pushFrom(windowId, edit::FIND_SOURCE); },
              "source_search_find",
              ShortcutCommand::FIND_SOURCE},
          SEARCH_TEXT{
              [windowId] { ctx().events.pushFrom(windowId, edit::SEARCH_TEXT); },
              "search_menu_text",
              ShortcutCommand::SEARCH_TEXT},
          SEARCH_SYMBOLS{
              [windowId] { ctx().events.pushFrom(windowId, edit::SEARCH_SYMBOLS); },
              "search_tab_symbols",
              ShortcutCommand::SEARCH_SYMBOLS},
          SEARCH_FILES{
              [windowId] { ctx().events.pushFrom(windowId, edit::SEARCH_FILES); },
              "search_tab_files",
              ShortcutCommand::SEARCH_FILES},
          REPLACE_SOURCE{
              [windowId] { ctx().events.pushFrom(windowId, edit::REPLACE_SOURCE); },
              "source_search_replace",
              ShortcutCommand::REPLACE_SOURCE},
          CLOSE_ACTIVE_SOURCE{
              [windowId] { ctx().events.pushFrom(windowId, edit::CLOSE_ACTIVE_SOURCE); },
              "source_close",
              ShortcutCommand::CLOSE_ACTIVE_SOURCE} {}

    KeymapManager::KeymapManager(
        NativeWindow &window,
        std::function<void()> requestQuit)
        : keymap{
              window.id,
              std::move(requestQuit)} {
        subscriptions.subscribe(KeyEvent::GLOBAL_SHORTCUT, [this, id = window.id](const auto &signal) {
            const auto &input = signal.payload;
            if (input.windowId != id || input.handled) {
                return;
            }
            if (capturedKeys.contains(input.key.code) || (capture && capture(input.key))) {
                capturedKeys.insert(input.key.code);
                input.handled = true;
                return;
            }
            const auto command = Keymap::match(ShortcutContext::GLOBAL, input.key);
            const auto binding = bindingFor(command);
            if (!binding) {
                return;
            }
            const auto defaultBinding = std::ranges::find(globalShortcuts, command, &Shortcut::command);
            if (command == ShortcutCommand::TOGGLE_BOTTOM_PANEL || command == ShortcutCommand::RUN_PROJECT ||
                command == ShortcutCommand::DEBUG_PROJECT || command == ShortcutCommand::BUILD_PROJECT ||
                !defaultBinding->chord.matches(input.key)) {
                input.handled = true;
                activate(*binding, input.key);
            }
        });
        subscriptions.subscribe(KeyEvent::KEY_PRESSED, [this, id = window.id](const auto &event) {
            if (event.windowId == id) {
                if (const auto binding = bindingFor(Keymap::match(ShortcutContext::GLOBAL, event.payload))) {
                    activate(*binding, event.payload);
                }
            }
        });
        subscriptions.subscribe(KeyEvent::KEY_RELEASED, [this, id = window.id](const auto &event) {
            if (event.windowId == id) {
                pressedKeys.erase(event.payload.code);
                capturedKeys.erase(event.payload.code);
            }
        });
    }

    void KeymapManager::captureShortcut(std::function<bool(const Key &)> handler) { capture = std::move(handler); }

    const KeymapBinding *KeymapManager::bindingFor(const ShortcutCommand command) const {
        for (const auto *binding :
             {&keymap.QUIT,
              &keymap.TOGGLE_BOTTOM_PANEL,
              &keymap.RUN_PROJECT,
              &keymap.DEBUG_PROJECT,
              &keymap.BUILD_PROJECT,
              &keymap.SAVE_SOURCE,
              &keymap.UNDO,
              &keymap.FIND_SOURCE,
              &keymap.SEARCH_TEXT,
              &keymap.SEARCH_SYMBOLS,
              &keymap.SEARCH_FILES,
              &keymap.REPLACE_SOURCE,
              &keymap.CLOSE_ACTIVE_SOURCE}) {
            if (binding->command == command) {
                return binding;
            }
        }
        return nullptr;
    }

    void KeymapManager::activate(
        const KeymapBinding &binding,
        const Key &key) {
        if (binding.action && pressedKeys.insert(key.code).second) {
            binding.action();
        }
    }
}
