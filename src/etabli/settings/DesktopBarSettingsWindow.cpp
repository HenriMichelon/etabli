module etabli.app.desktop_bar_settings_window;

import std;
import etabli.app.desktop_bar_item;
import etabli.app.events;
import etabli.app.settings_window;
import etabli.app.theme;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.check_box;
import etabli.ui.check_widget;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.icon_svg;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.utils;

namespace etabli {
    DesktopBarSettingsWindow::DesktopBarSettingsWindow(
        Rect workspace,
        Rect rect,
        DesktopBarConfiguration configuration,
        const theme::Theme &appearance)
        : SettingsWindow{
              _T("etabli_desktop_bar_settings"),
              workspace,
              rect,
              appearance.getDesktopBarSettingsMinimumHeight(),
              appearance},
          configuration{configuration} {}

    void DesktopBarSettingsWindow::onAttach() {
        SettingsWindow::onAttach();
        auto &content = getContent();
        const auto rowResource = std::format("height={}", appearance.getSettingsFieldHeight());
        const auto iconDirectory = getResourceDirectory() / "icons";
        for (std::size_t index = 0; index < checks.size(); ++index) {
            const auto row = content.create<ui::Panel>(rowResource, ui::Alignment::TOP);
            row->setDrawBackground(false);
            checks[index] = row->create<ui::CheckBox>(ui::Alignment::LEFTCENTER);
            const auto addMove = [&](std::size_t destination, const char *glyph) {
                const auto move = row->create<ui::Button>(
                    appearance.getDirectoryButtonResource(),
                    ui::Alignment::RIGHTCENTER);
                const auto icon = move->create<ui::IconSVG>(
                    appearance.getQuitIconResource(),
                    ui::Alignment::CENTER,
                    (iconDirectory / glyph).string(),
                    appearance.getIconStrokeWidth());
                icon->setScale(appearance.getIconScale());
                subscribe(ui::UIEvent::OnClick, move->id, [this, index, destination](const auto &) {
                    std::swap(configuration.items[index], configuration.items[destination]);
                    updateRows();
                    publishConfiguration();
                });
            };
            if (index + 1 < checks.size()) {
                addMove(index + 1, "arrow-down.svg");
            }
            if (index > 0) {
                addMove(index - 1, "arrow-up.svg");
            }
            labels[index] = row->create<ui::Text>(ui::Alignment::LEFTCENTER);
            subscribe(ui::UIEvent::OnStateChange, checks[index]->id, [this, index](const auto &) {
                auto &enabled = configuration.enabled(configuration.items[index]);
                const auto checked = checks[index]->getState() == ui::CheckWidget::CHECK;
                if (enabled != checked) {
                    enabled = checked;
                    publishConfiguration();
                }
            });
        }
        updateRows();
    }

    void DesktopBarSettingsWindow::updateRows() {
        const auto &items = configuration.items;
        for (std::size_t index = 0; index < items.size(); ++index) {
            const auto item = items[index];
            switch (item) {
            case DesktopBarItem::RUNNING_APPLICATIONS:
                labels[index]->setText(_T("etabli_desktop_bar_running_applications"));
                break;
            case DesktopBarItem::DATE_TIME:
                labels[index]->setText(_T("etabli_date_time_settings"));
                break;
            case DesktopBarItem::LOGOUT:
                labels[index]->setText(_T("etabli_logout"));
                break;
            }
            checks[index]->setState(configuration.enabled(item) ? ui::CheckWidget::CHECK : ui::CheckWidget::UNCHECK);
        }
    }

    void DesktopBarSettingsWindow::publishConfiguration() {
        ctx().events.push(DESKTOP_BAR_CONFIGURATION_CHANGED, configuration);
    }
}
