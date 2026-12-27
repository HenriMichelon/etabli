module etabli.edit.keymap;

import std;
import etabli.context;
import etabli.edit.events;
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

        struct KeyChord {
            std::variant<KeyCode, char32_t> key;
            KeyModifiers modifiers;
        };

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
    }

    ShortcutCommand Keymap::match(
        const ShortcutContext context,
        const Key &key) {
        for (const auto &shortcut : shortcuts(context)) {
            if (matchesChord(shortcut.chord.key, shortcut.chord.modifiers, key)) {
                return shortcut.command;
            }
        }
        return ShortcutCommand::NONE;
    }

    bool KeymapBinding::matches(const Key &input) const { return matchesChord(key, modifiers, input); }

    std::string KeymapBinding::shortcut() const {
        std::string label;
        if (const auto character = std::get_if<char32_t>(&key)) {
            const auto symbol = upperAscii(*character);
            if (symbol >= U'!' && symbol <= U'~') {
                label.push_back(static_cast<char>(symbol));
            }
        } else if (std::get<KeyCode>(key) == KeyCode::escape) {
            label = "Esc";
        } else if (const auto code = std::get<KeyCode>(key); code >= KeyCode::f5 && code <= KeyCode::f7) {
            label = std::format("F{}", static_cast<int>(code) - static_cast<int>(KeyCode::f5) + 5);
        }
        if (label.empty()) {
            return {};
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

    Keymap::Keymap(
        const unique_id windowId,
        std::function<void()> requestQuit)
        : QUIT{
              std::move(requestQuit),
              "menu_quit",
              U'q',
              {.ctrl = true}},
          TOGGLE_BOTTOM_PANEL{
              [windowId] { ctx().events.pushFrom(windowId, edit::TOGGLE_BOTTOM_PANEL); },
              "bottom_panel_collapse",
              KeyCode::escape,
              {.shift = true}},
          RUN_PROJECT{
              [windowId] { ctx().events.pushFrom(windowId, edit::RUN_PROJECT); },
              "toolbar_cmake_run",
              KeyCode::f5},
          DEBUG_PROJECT{
              [windowId] { ctx().events.pushFrom(windowId, edit::DEBUG_PROJECT); },
              "toolbar_cmake_debug",
              KeyCode::f6},
          BUILD_PROJECT{
              [windowId] { ctx().events.pushFrom(windowId, edit::BUILD_PROJECT); },
              "toolbar_cmake_build",
              KeyCode::f7},
          SAVE_SOURCE{
              [windowId] { ctx().events.pushFrom(windowId, edit::SAVE_SOURCE); },
              "source_save",
              saveSourceChord.key,
              saveSourceChord.modifiers},
          UNDO{
              [windowId] { ctx().events.pushFrom(windowId, edit::UNDO); },
              "source_undo",
              U'z',
              {.ctrl = true}},
          FIND_SOURCE{
              [windowId] { ctx().events.pushFrom(windowId, edit::FIND_SOURCE); },
              "source_search_find",
              findSourceChord.key,
              findSourceChord.modifiers},
          SEARCH_TEXT{
              [windowId] { ctx().events.pushFrom(windowId, edit::SEARCH_TEXT); },
              "search_menu_text",
              searchTextChord.key,
              searchTextChord.modifiers},
          SEARCH_SYMBOLS{
              [windowId] { ctx().events.pushFrom(windowId, edit::SEARCH_SYMBOLS); },
              "search_tab_symbols",
              searchSymbolsChord.key,
              searchSymbolsChord.modifiers},
          SEARCH_FILES{
              [windowId] { ctx().events.pushFrom(windowId, edit::SEARCH_FILES); },
              "search_tab_files",
              searchFilesChord.key,
              searchFilesChord.modifiers},
          REPLACE_SOURCE{
              [windowId] { ctx().events.pushFrom(windowId, edit::REPLACE_SOURCE); },
              "source_search_replace",
              replaceSourceChord.key,
              replaceSourceChord.modifiers},
          CLOSE_ACTIVE_SOURCE{
              [windowId] { ctx().events.pushFrom(windowId, edit::CLOSE_ACTIVE_SOURCE); },
              "source_close",
              closeActiveSourceChord.key,
              closeActiveSourceChord.modifiers} {}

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
            for (const auto *binding :
                 {&keymap.TOGGLE_BOTTOM_PANEL, &keymap.RUN_PROJECT, &keymap.DEBUG_PROJECT, &keymap.BUILD_PROJECT}) {
                if (binding->matches(input.key)) {
                    input.handled = true;
                    if (pressedKeys.insert(input.key.code).second) {
                        binding->action();
                    }
                    return;
                }
            }
        });
        subscriptions.subscribe(KeyEvent::KEY_PRESSED, [this, id = window.id](const auto &event) {
            if (event.windowId == id) {
                onKeyPressed(event.payload);
            }
        });
        subscriptions.subscribe(KeyEvent::KEY_RELEASED, [this, id = window.id](const auto &event) {
            if (event.windowId == id) {
                pressedKeys.erase(event.payload.code);
            }
        });
    }

    void KeymapManager::onKeyPressed(const Key &key) {
        if (!pressedKeys.insert(key.code).second) {
            return;
        }
        for (const auto *binding :
             {&keymap.QUIT,
              &keymap.SAVE_SOURCE,
              &keymap.UNDO,
              &keymap.FIND_SOURCE,
              &keymap.SEARCH_TEXT,
              &keymap.SEARCH_SYMBOLS,
              &keymap.SEARCH_FILES,
              &keymap.REPLACE_SOURCE,
              &keymap.CLOSE_ACTIVE_SOURCE}) {
            if (binding->action && binding->matches(key)) {
                binding->action();
                return;
            }
        }
    }
}
