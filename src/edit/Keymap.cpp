module etabli.edit.keymap;

import etabli.context;
import etabli.edit.events;

namespace etabli::edit {
    namespace {
        char32_t upperAscii(const char32_t symbol) {
            return symbol >= U'a' && symbol <= U'z' ? symbol - U'a' + U'A' : symbol;
        }

    }

    bool KeymapBinding::matches(const Key &input) const {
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

    std::string KeymapBinding::shortcut() const {
        std::string label;
        if (const auto character = std::get_if<char32_t>(&key)) {
            const auto symbol = upperAscii(*character);
            if (symbol >= U'!' && symbol <= U'~') {
                label.push_back(static_cast<char>(symbol));
            }
        } else if (std::get<KeyCode>(key) == KeyCode::escape) {
            label = "Esc";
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
              {.shift = true}} {}

    KeymapManager::KeymapManager(
        NativeWindow &window,
        std::function<void()> requestQuit)
        : keymap{
              window.id,
              std::move(requestQuit)} {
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
        if (keymap.QUIT.action && keymap.QUIT.matches(key)) {
            keymap.QUIT.action();
        } else if (keymap.TOGGLE_BOTTOM_PANEL.matches(key)) {
            keymap.TOGGLE_BOTTOM_PANEL.action();
        }
    }
}
