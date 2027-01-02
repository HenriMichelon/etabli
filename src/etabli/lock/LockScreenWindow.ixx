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

export module etabli.lock.screen_window;

import std;
import etabli.app.theme;
import etabli.ui.form_window;
import etabli.ui.icon_svg;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.ui.text_edit;

export namespace etabli {
    class LockScreenWindow : public ui::FormWindow {
    public:
        LockScreenWindow(
            const theme::Theme &appearance,
            bool french,
            float outputAspect);

        void onAttach() override;
        void setOutputAspect(float aspect);
        void update(
            bool hasPassword,
            bool authenticating,
            bool denied);

    private:
        const theme::Theme &appearance;
        const bool french;
        const theme::LockScreenLayout layout;
        float outputAspect;
        std::shared_ptr<ui::IconSVG> icon;
        std::shared_ptr<ui::Panel> iconGap;
        std::shared_ptr<ui::TextEdit> password;
        std::shared_ptr<ui::Text> status;
    };
}
