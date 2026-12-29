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
import etabli.workbench.category_window;
import etabli.workbench.desktop_icon;
import etabli.workbench.events;
import etabli.workbench.theme;
import etabli.workbench.tool_catalog;

namespace etabli::workbench {
    WorkbenchWindow::WorkbenchWindow(const NativeWindowConfiguration &configuration) : window{configuration} {
        window.setUiDefaultStyle(theme::createStyle());
        desktop = window.createUiWindow(RECT_FULLSCREEN);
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
            if (entry.kind == DesktopEntryKind::CATEGORY) {
                categoryIcons.emplace(entry.id, icon);
            }
            if (!desktop->getFocusedWidget()) {
                icon->setFocus();
            }
        }
        subscriptions.subscribe(OPEN_CATEGORY, [this](const auto &event) { openCategory(event.payload); });
        subscriptions.subscribe(ACTIVATE_CATEGORY, [this](const auto &event) { activateCategory(event.payload); });
        subscriptions.subscribe(CLOSE_CATEGORY, [this](const auto &event) { closeCategory(event.payload); });
    }

    void WorkbenchWindow::openCategory(const std::string &id) {
        const auto open = std::ranges::find(categories, std::string_view{id}, &CategoryWindow::getCategoryId);
        if (open != categories.end()) {
            activateCategory(id);
            if (!(*open)->getFocusedWidget()) {
                (*open)->focusNextWidget();
            }
            return;
        }

        const auto entry = std::ranges::find_if(DESKTOP_ENTRIES, [&id](const DesktopEntry &item) {
            return item.kind == DesktopEntryKind::CATEGORY && item.id == id;
        });
        if (entry == DESKTOP_ENTRIES.end()) {
            return;
        }

        const Rect workspace{
            0.0f,
            theme::STATUS_BAR_HEIGHT,
            desktop->getWidth(),
            desktop->getHeight() - theme::TITLE_BAR_HEIGHT - theme::STATUS_BAR_HEIGHT,
        };
        auto rect = theme::CATEGORY_INITIAL_RECT;
        if (const auto saved = savedRects.find(id); saved != savedRects.end()) {
            rect = saved->second;
        } else {
            const auto offset = static_cast<float>(categories.size()) * theme::CATEGORY_CASCADE_OFFSET;
            rect.x += offset;
            rect.y -= offset;
        }
        rect.x = std::clamp(rect.x, workspace.x, workspace.x + workspace.width - rect.width);
        rect.y = std::clamp(rect.y, workspace.y, workspace.y + workspace.height - rect.height);

        const auto category = std::make_shared<CategoryWindow>(*entry, workspace, rect);
        window.addUiWindow(category);
        categories.push_back(category);
        window.activateUiWindow(category);
        category->focusNextWidget();
    }

    void WorkbenchWindow::activateCategory(std::string_view id) {
        const auto category = std::ranges::find(categories, std::string_view{id}, &CategoryWindow::getCategoryId);
        if (category != categories.end()) {
            window.activateUiWindow(*category);
            categories.splice(categories.end(), categories, category);
        }
    }

    void WorkbenchWindow::closeCategory(const std::string &id) {
        const auto found = std::ranges::find(categories, std::string_view{id}, &CategoryWindow::getCategoryId);
        if (found == categories.end()) {
            return;
        }

        const auto category = *found;
        savedRects.insert_or_assign(id, category->getRect());
        categories.erase(found);

        if (!categories.empty()) {
            const auto &next = categories.back();
            window.activateUiWindow(next);
            next->focusNextWidget();
        } else {
            const auto shortcut = categoryIcons.find(id);
            if (shortcut != categoryIcons.end()) {
                if (const auto icon = shortcut->second.lock()) {
                    icon->setFocus();
                }
            }
        }
        category->close();
    }
}
