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

export module etabli.edit.projects.cmake.toolbar;

import std;
import etabli.edit.context;
import etabli.edit.projects.cmake.actions;
import etabli.edit.ui.theme;
import etabli.event_handler_manager;
import etabli.event_manager;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.drop_down_list;

export namespace etabli::edit {
    class CMakeToolBar : public ui::Widget {
    public:
        CMakeToolBar(
            Context &context,
            const Theme &theme,
            EventId projectId);

        void onAttach() override;
        void onDetach() override;

    private:
        Context &context;
        const Theme &theme;
        EventId projectId;
        std::shared_ptr<ui::DropDownList> targets;
        std::shared_ptr<ui::DropDownList> debuggers;
        std::shared_ptr<ui::DropDownList> buildTypes;
        std::shared_ptr<ui::Button> configure;
        std::shared_ptr<ui::Button> build;
        std::shared_ptr<ui::Button> clean;
        std::shared_ptr<ui::Button> run;
        std::shared_ptr<ui::Button> debug;
        std::shared_ptr<ui::Button> stop;

        void resizeControls();
        void refreshControls(const CMakeToolbarState &state);
    };
}
