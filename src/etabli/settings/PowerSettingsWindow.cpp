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

module etabli.app.power_settings_window;

import etabli.app.idle_settings_window;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.locale;
import etabli.platform.wayland.display_settings;

namespace etabli {
    PowerSettingsWindow::PowerSettingsWindow(
        Rect workspace,
        Rect rect,
        const theme::Theme &appearance)
        : IdleSettingsWindow{
              _T("etabli_power_settings"),
              workspace,
              rect,
              {{IdleSetting::OutputDelay,
                "etabli_idle_output_delay",
                true},
               {IdleSetting::LidLock,
                "etabli_idle_lid_lock",
                false},
               {IdleSetting::LidOutputOff,
                "etabli_idle_lid_output_off",
                false}},
              appearance} {}
}
