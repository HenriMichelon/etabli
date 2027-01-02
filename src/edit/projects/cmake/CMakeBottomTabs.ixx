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

export module etabli.edit.projects.cmake.bottom_tabs;

import std;
import etabli.edit.context;
import etabli.edit.project_preferences;
import etabli.edit.sources.debug_panel;
import etabli.edit.ui.panel.bottom;
import etabli.edit.ui.panel.log;
import etabli.edit.ui.theme;
import etabli.event_handler_manager;
import etabli.event_subscriptions;

export namespace etabli::edit {
    class CMakeBottomTabs {
    public:
        CMakeBottomTabs(
            BottomPanel &panel,
            Context &context,
            const Theme &theme,
            const std::filesystem::path &directory,
            ProjectPreferences &preferences,
            EventId projectId,
            const std::string &label);

        void setProjectActive(bool active);

    private:
        BottomPanel &panel;
        std::shared_ptr<LogPanel> output;
        std::shared_ptr<DebugPanel> debugger;
        EventSubscriptions subscriptions;
    };
}
