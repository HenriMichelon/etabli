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

export module etabli.app.session_actions;

import std;

export namespace etabli {
    enum class SessionMode { APPLICATION, NESTED, LOGIN };

    enum class SessionAction { LOGOUT, RESTART, POWER_OFF, SUSPEND, HIBERNATE, HYBRID_SLEEP, SWITCH_USER, LOCK };

    struct SessionActionAppearance {
        SessionAction action;
        const char *label;
        const char *icon;
    };

    inline constexpr std::array sessionActionAppearance{
        SessionActionAppearance{SessionAction::LOCK, "etabli_session_lock", "etabli-lock.svg"},
        SessionActionAppearance{SessionAction::LOGOUT, "etabli_logout", "etabli-logout.svg"},
        SessionActionAppearance{SessionAction::RESTART, "etabli_logout_restart", "etabli-restart.svg"},
        SessionActionAppearance{SessionAction::POWER_OFF, "etabli_logout_power_off", "etabli-power-off.svg"},
        SessionActionAppearance{SessionAction::SUSPEND, "etabli_logout_suspend", "etabli-suspend.svg"},
        SessionActionAppearance{SessionAction::HIBERNATE, "etabli_logout_hibernate", "etabli-hibernate.svg"},
        SessionActionAppearance{SessionAction::HYBRID_SLEEP, "etabli_logout_hybrid_sleep", "etabli-hybrid-sleep.svg"},
        SessionActionAppearance{SessionAction::SWITCH_USER, "etabli_logout_switch_user", "etabli-switch-user.svg"},
    };

    using SessionActionSelection = std::bitset<sessionActionAppearance.size()>;

    constexpr unsigned long defaultSessionActionMask = (1UL << static_cast<unsigned>(SessionAction::POWER_OFF)) |
                                                       (1UL << static_cast<unsigned>(SessionAction::LOCK));

    constexpr bool endsSession(SessionAction action) {
        return action == SessionAction::LOGOUT || action == SessionAction::RESTART ||
               action == SessionAction::POWER_OFF;
    }

    std::vector<SessionAction> getAvailableSessionActions(SessionMode mode = SessionMode::APPLICATION);
    std::string getSessionUserName();
    std::optional<std::string> performSessionAction(
        SessionAction action,
        SessionMode mode = SessionMode::APPLICATION);
}
