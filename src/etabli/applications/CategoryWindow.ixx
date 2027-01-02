/*
 * GNU LGPL v3 with AI Restrictions
 * Copyright (c) 2026-present, Henri Michelon
 *
 * This software is licensed under the GNU Lesser General Public
 * License version 3 (LGPL v3), with additional restrictions
 * prohibiting its use for training or improving artificial
 * intelligence and machine learning systems.
 *
 * Commercial use, modification, and redistribution are permitted,
 * subject to the terms and conditions of the license.
 *
 * This software is provided "AS IS", without warranty of any kind.
 *
 * See the LICENSE file at the root of this repository for
 * the complete license terms and conditions.
 */

export module etabli.app.applications.category_window;

import std;
import etabli.app.desktop_shortcut;
import etabli.app.workbench_window;
import etabli.geometry_2d;
import etabli.types;
import etabli.ui.core;
import etabli.ui.tooltip;
import etabli.ui.table;
import etabli.window_event;
import etabli.app.theme;
import etabli.app.applications.tool_catalog;

export namespace etabli {
    inline const DesktopEntry ALL_APPLICATIONS_ENTRY{
        .kind = DesktopEntryKind::CATEGORY,
        .id = "all-applications",
        .label = "etabli_all_applications",
        .icon = "etabli-applications.svg",
    };

    inline const DesktopEntry CATEGORIES_ENTRY{
        .kind = DesktopEntryKind::CATEGORY,
        .id = "categories",
        .label = "etabli_categories",
        .icon = "etabli-folder-applications.svg",
    };

    class CategoryWindow final : public WorkbenchWindow {
    public:
        CategoryWindow(
            DesktopEntry category,
            const ToolCatalog &catalog,
            std::span<const std::string> favorites,
            Rect workspace,
            Rect initialRect,
            bool listView,
            float zoom,
            bool showHiddenFiles,
            const theme::Theme &appearance,
            ui::TooltipManager &tooltips);

        std::string_view getCategoryId() const { return category.id; }

        void refreshCatalog();
        void setFavorites(std::span<const std::string> favorites);
        void onAttach() override;
        bool shouldFocusFirstWidgetOnRestore() const override { return false; }
        std::optional<DesktopShortcut> getDesktopShortcut(int32 row) const override;
        bool onShortcutKey(const Key &key) override;

    private:
        std::vector<int32> visibleTools;
        DesktopEntry category;
        const ToolCatalog &catalog;
        ui::TooltipManager &tooltips;
        std::vector<DesktopEntry> tools;
        std::vector<std::string> favoriteIds;
        ui::Table::SortOrder sortOrder{ui::Table::SortOrder::NONE};

        void showEntryMenu(
            float x,
            float y);

        void populateTools();
        void applySort();
        void showEntries(int32 selection);
        void toggleView() override;
        void onZoomChanged() override;
        void sortEntries(ui::Table::SortOrder order);

        void activate(
            const DesktopEntry &entry,
            bool inCurrentWindow = false);

        int32 selectedTool() const;
        void onNameFilterChanged() override;
    };
}
