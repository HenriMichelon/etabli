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

module etabli.app.settings_window;

import std;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.ui.floating_window;
import etabli.ui.form_window;
import etabli.utils;

namespace etabli {
    SettingsWindow::SettingsWindow(
        std::string title,
        Rect workspace,
        Rect rect,
        float minimumHeight,
        const theme::Theme &appearance)
        : ui::FormWindow{
              ui::FloatingWindowConfiguration{
                  .title = std::move(title),
                  .initialRect = rect,
                  .workspace = workspace,
                  .minimumWidth = appearance.getLayout().categoryMinimumSize.width +
                                  2 * appearance.getFormWindowPadding(),
                  .minimumHeight = minimumHeight + 2 * appearance.getFormWindowPadding()},
              appearance.createWorkbenchWindowStyle(),
              appearance.getFormWindowPadding()},
          appearance{appearance} {
        setDefaultKeyboardCloseEnabled(false);
    }
}
