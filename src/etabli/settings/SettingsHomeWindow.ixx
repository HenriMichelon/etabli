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

export module etabli.app.settings_home_window;

import std;
import etabli.app.desktop_shortcut;
import etabli.app.theme;
import etabli.app.workbench_window;
import etabli.geometry_2d;
import etabli.types;
import etabli.window_event;

export namespace etabli {
    class SettingsHomeWindow : public WorkbenchWindow {
    public:
        SettingsHomeWindow(
            Rect workspace,
            Rect rect,
            bool listView,
            float zoom,
            bool showHiddenFiles,
            const theme::Theme &appearance,
            bool hardwareAvailable);
        void onAttach() override;
        bool shouldFocusFirstWidgetOnRestore() const override { return false; }

    private:
        std::vector<int32> visibleEntries;
        bool hardwareAvailable;

        std::optional<DesktopShortcut> getDesktopShortcut(int32 row) const override;
        std::array<
            DesktopShortcut,
            5>
        getShortcuts() const;
        bool onShortcutKey(const Key &key) override;
        void toggleView() override;
        void onZoomChanged() override;
        void showEntries(int32 selection);

        void onNameFilterChanged() override;
    };
}
