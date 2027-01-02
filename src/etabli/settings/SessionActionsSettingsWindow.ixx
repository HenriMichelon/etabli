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

export module etabli.app.session_actions_settings_window;

import etabli.app.session_actions;
import etabli.app.settings_window;
import etabli.app.theme;
import etabli.geometry_2d;

export namespace etabli {
    class SessionActionsSettingsWindow : public SettingsWindow {
    public:
        SessionActionsSettingsWindow(
            Rect workspace,
            Rect rect,
            SessionActionSelection actions,
            bool saveExternalSession,
            const theme::Theme &appearance);

        SessionActionSelection getActions() const { return actions; }
        bool savesExternalSession() const { return saveExternalSession; }

    protected:
        void onAttach() override;

    private:
        SessionActionSelection actions;
        bool saveExternalSession;
    };
}
