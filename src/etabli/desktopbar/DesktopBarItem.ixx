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

export module etabli.app.desktop_bar_item;

import std;
import etabli.app.session_actions;

export namespace etabli {
    enum class DesktopBarItem { RUNNING_APPLICATIONS, DATE_TIME, LOGOUT };

    enum class DesktopBarPosition { TOP, BOTTOM };

    struct DesktopBarConfiguration {
        static constexpr std::size_t itemCount{3};
        std::array<DesktopBarItem, itemCount> items{
            DesktopBarItem::RUNNING_APPLICATIONS, DesktopBarItem::DATE_TIME, DesktopBarItem::LOGOUT};
        std::array<bool, itemCount> enabledItems{true, true, true};
        SessionActionSelection sessionActions{defaultSessionActionMask};
        DesktopBarPosition position{DesktopBarPosition::TOP};

        bool &enabled(DesktopBarItem item) { return enabledItems[static_cast<std::size_t>(item)]; }
        bool enabled(DesktopBarItem item) const { return enabledItems[static_cast<std::size_t>(item)]; }
    };
}
