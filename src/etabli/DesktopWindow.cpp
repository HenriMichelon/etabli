module etabli.app.desktop_window;

import etabli.app.events;
import etabli.app.keymap;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.ui.core;
import etabli.window_event;

namespace etabli {
    DesktopWindow::DesktopWindow(const Rect &rect) : ui::Window{rect} {}

    bool DesktopWindow::onShortcutKey(const Key &key) {
        if (Keymap::instance().match(ShortcutContext::DESKTOP, key) != ShortcutCommand::QUIT) {
            return false;
        }
        ctx().events.push(QUIT);
        return true;
    }
}
