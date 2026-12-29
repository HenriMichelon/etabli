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
import etabli.ui.floating_window;
import etabli.ui.icon_svg;
import etabli.ui.icon;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.utils;
import etabli.window_event;
import etabli.workbench.category_window;
import etabli.ui.desktop_icon;
import etabli.workbench.events;
import etabli.workbench.theme;
import etabli.workbench.tool_catalog;

namespace etabli::workbench {
    WorkbenchWindow::WorkbenchWindow(
        const NativeWindowConfiguration &configuration,
        const ToolCatalog &catalog,
        const theme::Theme &appearance)
        : catalog{catalog},
          appearance{appearance},
          window{configuration} {
        window.setUiDefaultStyle(appearance.createStyle());
        window.setUiDefaultFontScale(appearance.getFontScale());
        if (const auto threshold = appearance.getFontSdfThreshold()) {
            window.setUiDefaultFontSdfThreshold(*threshold);
        }
        window.setUiDefaultFontSdfEdgeWidth(appearance.getFontSdfEdgeWidth());
        desktop = window.createUiWindow(RECT_FULLSCREEN);
        const auto iconDirectory = getResourceDirectory() / "icons";
        const auto &layout = appearance.getLayout();

        const auto bar = desktop->create<ui::Box>(appearance.getStatusBarResource(), ui::Alignment::TOP);
        bar->setPadding(layout.statusBarPadding);
        const auto quit = bar->create<ui::Button>(appearance.getQuitButtonResource(), ui::Alignment::RIGHTCENTER);
        const auto quitIcon = quit->create<ui::IconSVG>(
            appearance.getQuitIconResource(),
            ui::Alignment::CENTER,
            (iconDirectory / appearance.getQuitIcon()).string(),
            appearance.getIconStrokeWidth());
        quitIcon->setScale(appearance.getIconScale());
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

        const auto status = bar->create<ui::Text>(ui::Alignment::LEFTCENTER);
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
        grid->setPadding(layout.desktopPadding);
        const auto iconResource = appearance.getDesktopIconResource();
        const auto glyphResource = appearance.getGlyphResource();
        for (const auto &entry : catalog.getEntries()) {
            const auto icon = grid->create<ui::DesktopIcon>(iconResource, ui::Alignment::LEFTTOP);
            icon->setPadding(layout.iconPadding);
            icon->setContent(_T(entry.label), (iconDirectory / entry.icon).string(), glyphResource);
            desktop->subscribe(ui::DesktopIcon::ACTIVATED, icon->id, [kind = entry.kind, id = entry.id](const auto &) {
                const auto &request = kind == DesktopEntryKind::TOOL ? LAUNCH_TOOL : OPEN_CATEGORY;
                ctx().events.push(request, id);
            });
            if (entry.kind == DesktopEntryKind::CATEGORY) {
                categoryIcons.emplace(entry.id, icon);
            }
            if (!desktop->getFocusedWidget()) {
                icon->setFocus();
            }
        }
        subscriptions.subscribe(OPEN_CATEGORY, [this](const auto &event) { openCategory(event.payload); });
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

        const auto *entry = catalog.find(DesktopEntryKind::CATEGORY, id);
        if (!entry) {
            return;
        }

        const auto &layout = appearance.getLayout();
        const Rect workspace{
            0.0f,
            0.0f,
            desktop->getWidth(),
            desktop->getHeight() - layout.statusBarHeight,
        };
        auto rect = layout.categoryInitialRect;
        if (const auto saved = savedRects.find(id); saved != savedRects.end()) {
            rect = saved->second;
        } else {
            const auto offset = static_cast<float>(categories.size()) * layout.categoryCascadeOffset;
            rect.x += offset;
            rect.y -= offset;
        }
        const auto
            category = std::make_shared<CategoryWindow>(*entry, catalog.getEntries(), workspace, rect, appearance);
        window.addUiWindow(category);
        category->subscribe(ui::UIEvent::OnGotFocus, category->id, [this, id](const auto &) { activateCategory(id); });
        category->subscribe(ui::UIEvent::OnClose, category->id, [this, id](const auto &) { closeCategory(id); });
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
