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

export module etabli.edit.projects.docker.toolbar;

import std;
import etabli.edit.context;
import etabli.edit.ui.theme;
import etabli.event_handler_manager;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.drop_down_list;

export namespace etabli::edit {
    class DockerToolBar : public ui::Widget {
    public:
        DockerToolBar(
            Context &context,
            const Theme &theme,
            EventId projectId);

        void onAttach() override;
        void onDetach() override;

    private:
        Context &context;
        const Theme &theme;
        EventId projectId;
        std::shared_ptr<ui::DropDownList> services;
        std::array<std::shared_ptr<ui::Button>, 3> buttons;
        std::vector<std::string> serviceNames;

        void resizeControls();
    };
}
