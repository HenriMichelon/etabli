module etabli.workbench.window;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.native_window;
import etabli.resources.unique;
import etabli.ui.alignment;
import etabli.ui.box;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.icon_svg;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.utils;
import etabli.window_event;
import etabli.workbench.desktop_icon;
import etabli.workbench.events;
import etabli.workbench.theme;
import etabli.workbench.tool_catalog;

namespace etabli::workbench {
    WorkbenchWindow::WorkbenchWindow(const NativeWindowConfiguration &configuration) : window{configuration} {
        window.setUiDefaultStyle(theme::createStyle());
        const auto desktop = window.createUiWindow(RECT_FULLSCREEN);
        const auto iconDirectory = getResourceDirectory() / "icons";

        const auto bar = desktop->create<ui::Box>(std::string{theme::TITLE_BAR_RESOURCE}, ui::Alignment::TOP);
        bar->setPadding(theme::TITLE_BAR_PADDING);
        const auto quit = bar->create<ui::Button>(std::string{theme::QUIT_BUTTON_RESOURCE}, ui::Alignment::LEFTCENTER);
        quit->create<ui::IconSVG>(
            std::string{theme::QUIT_ICON_RESOURCE},
            ui::Alignment::CENTER,
            (iconDirectory / "workbench-quit.svg").string());
        bar->create<ui::Text>(ui::Alignment::LEFTCENTER, _T("workbench_title"));
        desktop->subscribe(ui::UIEvent::OnClick, quit->id, [](const auto &) { ctx().events.push(QUIT); });
        desktop->subscribe(ui::UIEvent::OnKeyDown, quit->id, [](const auto &event) {
            if (event.payload.key == KeyCode::enter) {
                ctx().events.push(QUIT);
            }
        });
        desktop->subscribe(ui::UIEvent::OnKeyDown, desktop->id, [](const auto &event) {
            if (event.payload.key == KeyCode::escape) {
                ctx().events.push(QUIT);
            }
        });

        const auto statusBar = desktop->create<ui::Box>(std::string{theme::STATUS_BAR_RESOURCE}, ui::Alignment::BOTTOM);
        statusBar->setPadding(theme::TITLE_BAR_PADDING);
        statusBar->setDrawBackground(false);
        const auto status = statusBar->create<ui::Text>(ui::Alignment::LEFTCENTER);
        desktop->subscribe(TOOL_LAUNCH_FAILED, [status](const auto &event) {
            const auto &failure = event.payload;
            auto message = std::format("{} {}", _T("workbench_launch_failed"), _T(failure.label));
            if (!failure.reason.empty()) {
                message += " — " + failure.reason;
            }
            status->setText(message);
        });
        desktop->subscribe(TOOL_LAUNCHED, [status](const auto &) { status->setText({}); });

        const auto grid = desktop->create<ui::Panel>(ui::Alignment::FILL);
        grid->setDrawBackground(false);
        grid->setPadding(theme::DESKTOP_PADDING);
        for (const auto &entry : DESKTOP_ENTRIES) {
            const auto icon = grid->create<DesktopIcon>(
                std::string{theme::DESKTOP_ICON_RESOURCE},
                ui::Alignment::LEFTTOP);
            icon->setContent(_T(entry.label), (iconDirectory / entry.icon).string());
            desktop->subscribe(DESKTOP_ICON_ACTIVATED, icon->id, [entry](const auto &) {
                const auto &request = entry.kind == DesktopEntryKind::TOOL ? LAUNCH_TOOL : OPEN_CATEGORY;
                ctx().events.push(request, std::string{entry.id});
            });
            if (!desktop->getFocusedWidget()) {
                icon->setFocus();
            }
        }
    }
}
