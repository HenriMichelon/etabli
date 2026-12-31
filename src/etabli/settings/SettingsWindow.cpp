module etabli.app.settings_window;

import std;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.ui.floating_window;
import etabli.ui.form_window;
import etabli.utils;

namespace etabli {
    SettingsWindow::SettingsWindow(
        std::string title,
        Rect workspace,
        Rect rect,
        float minimumHeight,
        const theme::Theme &appearance)
        : ui::FormWindow{
              ui::FloatingWindowConfiguration{
                  .title = std::move(title),
                  .initialRect = rect,
                  .workspace = workspace,
                  .minimumWidth = appearance.getLayout().categoryMinimumSize.width +
                                  2 * appearance.getFormWindowPadding(),
                  .minimumHeight = minimumHeight + 2 * appearance.getFormWindowPadding()},
              appearance.createWorkbenchWindowStyle(getResourceDirectory() / "icons"),
              appearance.getFormWindowPadding()},
          appearance{appearance} {
        setDefaultKeyboardCloseEnabled(false);
    }
}
