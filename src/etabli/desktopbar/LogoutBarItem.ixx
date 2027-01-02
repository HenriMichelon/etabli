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

export module etabli.app.logout_bar_item;

import etabli.app.session_actions;
import etabli.app.theme;
import etabli.ui.core;

export namespace etabli {
    class LogoutBarItem : public ui::Widget {
    public:
        LogoutBarItem(
            const theme::Theme &appearance,
            SessionActionSelection actions);

    protected:
        void onAttach() override;
        void eventAspectRatioChanged() override;

    private:
        const theme::Theme &appearance;
        SessionActionSelection actions;

        void resizeIcons();
    };
}
