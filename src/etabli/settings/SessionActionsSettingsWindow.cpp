module etabli.app.session_actions_settings_window;

import std;
import etabli.app.events;
import etabli.app.session_actions;
import etabli.app.settings_window;
import etabli.app.theme;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.check_box;
import etabli.ui.check_widget;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.icon_svg;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.utils;

namespace etabli {
    SessionActionsSettingsWindow::SessionActionsSettingsWindow(
        Rect workspace,
        Rect rect,
        SessionActionSelection actions,
        const theme::Theme &appearance)
        : SettingsWindow{
              _T("etabli_desktop_bar_session_actions"),
              workspace,
              rect,
              appearance.getSessionActionsSettingsMinimumHeight(),
              appearance},
          actions{actions} {}

    void SessionActionsSettingsWindow::onAttach() {
        SettingsWindow::onAttach();
        auto &content = getContent();
        const auto rowResource = std::format("height={}", appearance.getSettingsFieldHeight());
        const auto iconDirectory = getResourceDirectory() / "icons";
        for (const auto &entry : sessionActionAppearance) {
            const auto index = static_cast<std::size_t>(entry.action);
            const auto row = content.create<ui::Panel>(rowResource, ui::Alignment::TOP);
            row->setDrawBackground(false);
            const auto check = row->create<ui::CheckBox>(ui::Alignment::LEFTCENTER);
            check->setState(actions.test(index) ? ui::CheckWidget::CHECK : ui::CheckWidget::UNCHECK);
            const auto icon = row->create<ui::IconSVG>(
                appearance.getQuitIconResource(),
                ui::Alignment::LEFTCENTER,
                (iconDirectory / entry.icon).string(),
                0.0f);
            icon->setScale(appearance.getIconScale());
            row->create<ui::Text>(ui::Alignment::LEFTCENTER, _T(entry.label));
            subscribe(ui::UIEvent::OnStateChange, check->id, [this, index, check](const auto &) {
                const auto checked = check->getState() == ui::CheckWidget::CHECK;
                if (actions.test(index) != checked) {
                    actions.set(index, checked);
                    ctx().events.push(DESKTOP_SESSION_ACTIONS_CHANGED, actions);
                }
            });
        }
    }
}
