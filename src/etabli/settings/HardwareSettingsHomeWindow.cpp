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

module etabli.app.hardware_settings_home_window;

import etabli.app.desktop_settings_home_window;
import etabli.app.theme;
import etabli.geometry_2d;

namespace etabli {
    HardwareSettingsHomeWindow::HardwareSettingsHomeWindow(
        Rect workspace,
        Rect rect,
        bool listView,
        float zoom,
        bool showHiddenFiles,
        const theme::Theme &appearance)
        : DesktopSettingsHomeWindow{
              workspace,
              rect,
              listView,
              zoom,
              showHiddenFiles,
              appearance} {}
}
