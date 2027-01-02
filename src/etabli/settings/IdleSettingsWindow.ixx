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

export module etabli.app.idle_settings_window;

import std;
import etabli.app.settings_window;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.platform.wayland.display_settings;
import etabli.timer;
import etabli.ui.drop_down_list;

export namespace etabli {
    struct IdleSettingsField {
        IdleSetting key;
        const char *label;
        bool delay;
    };

    class IdleSettingsWindow : public SettingsWindow {
    protected:
        IdleSettingsWindow(
            std::string title,
            Rect workspace,
            Rect rect,
            std::initializer_list<IdleSettingsField> fields,
            const theme::Theme &appearance);
        void onAttach() override;
        void onDetach() override;

    private:
        std::vector<IdleSettingsField> fields;
        std::vector<std::shared_ptr<ui::DropDownList>> controls;
        WaylandDisplaySettings connection;
        std::shared_ptr<Timer> pollTimer;

        void poll();
    };
}
