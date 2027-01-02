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

export module etabli.app.authentication_dialog;

import std;
import etabli.app.authentication_agent;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.ui.button;
import etabli.ui.drop_down_list;
import etabli.ui.form_window;
import etabli.ui.text;
import etabli.ui.text_edit;
import etabli.window_event;

export namespace etabli {
    class AuthenticationDialog : public ui::FormWindow {
    public:
        AuthenticationDialog(
            AuthenticationAgent &agent,
            const AuthenticationRequest &request,
            const theme::Theme &appearance,
            Rect workspace);
        void onAttach() override;
        void onDetach() override;
        bool onKeyDown(KeyCode key) override;
        unsigned long getRequestId() const { return view.id; }
        void update(const AuthenticationRequest &request);

    private:
        AuthenticationAgent &agent;
        AuthenticationRequest view;
        const theme::Theme &appearance;
        std::shared_ptr<ui::DropDownList> identities;
        std::shared_ptr<ui::Text> prompt;
        std::shared_ptr<ui::Text> status;
        std::shared_ptr<ui::Text> actionLabel;
        std::shared_ptr<ui::TextEdit> response;
        std::shared_ptr<ui::Button> action;

        void submit();
        void updateControls();
    };
}
