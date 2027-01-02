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

export module etabli.app.desktop_bar_settings_window;

import std;
import etabli.app.desktop_bar_item;
import etabli.app.settings_window;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.ui.button;
import etabli.ui.check_box;
import etabli.ui.drop_down_list;
import etabli.ui.text;

export namespace etabli {
    class DesktopBarSettingsWindow : public SettingsWindow {
    public:
        DesktopBarSettingsWindow(
            Rect workspace,
            Rect rect,
            DesktopBarConfiguration configuration,
            const theme::Theme &appearance);

        DesktopBarConfiguration getConfiguration() const { return configuration; }

    protected:
        void onAttach() override;

    private:
        DesktopBarConfiguration configuration;
        std::shared_ptr<ui::DropDownList> positionField;
        std::array<std::shared_ptr<ui::CheckBox>, DesktopBarConfiguration::itemCount> checks;
        std::array<std::shared_ptr<ui::Text>, DesktopBarConfiguration::itemCount> labels;

        std::array<std::shared_ptr<ui::Button>, DesktopBarConfiguration::itemCount> settingsButtons;

        void updateRows();
        void publishConfiguration();
    };
}
