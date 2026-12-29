module etabli.app.settings_window;

import etabli.app.events;
import etabli.app.theme;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.desktop_icon;
import etabli.ui.floating_window;
import etabli.ui.panel;
import etabli.utils;

namespace etabli {
    SettingsWindow::SettingsWindow(
        Rect workspace,
        Rect rect,
        const theme::Theme &appearance)
        : ui::FloatingWindow{
              ui::FloatingWindowConfiguration{
                  .title = _T("etabli_settings"),
                  .initialRect = rect,
                  .workspace = workspace,
                  .minimumWidth = appearance.getLayout().categoryMinimumSize.width,
                  .minimumHeight = appearance.getLayout().categoryMinimumSize.height},
              appearance.createWorkbenchWindowStyle(getResourceDirectory() / "icons")},
          appearance{appearance} {}

    void SettingsWindow::onAttach() {
        ui::FloatingWindow::onAttach();
        const auto icon = getContent().create<ui::DesktopIcon>(
            appearance.getDesktopIconResource(),
            ui::Alignment::LEFTTOP);
        icon->setDefaultKeyboardActivationEnabled(false);
        icon->setPadding(appearance.getLayout().iconPadding);
        icon->setContent(
            _T("etabli_keymap"),
            (getResourceDirectory() / "icons" / appearance.getKeymapIcon()).string(),
            appearance.getGlyphResource());
        icon->subscribe(ui::DesktopIcon::ACTIVATED, icon->id, [](const auto &) { ctx().events.push(OPEN_KEYMAP); });
    }
}
