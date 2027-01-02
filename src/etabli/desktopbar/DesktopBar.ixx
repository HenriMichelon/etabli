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

export module etabli.app.desktop_bar;

import std;
import etabli.app.desktop_bar_item;
import etabli.app.session_actions;
import etabli.app.theme;
import etabli.ui.box;
import etabli.ui.core;
import etabli.window_event;

export namespace etabli {
    class DesktopBar : public ui::Box {
    public:
        DesktopBar(
            const theme::Theme &appearance,
            std::string dateFormat,
            std::string timeFormat,
            DesktopBarConfiguration configuration,
            bool localSession = false);

        void setAvailableSessionActions(SessionActionSelection actions);

    protected:
        void onAttach() override;
        bool eventMouseUp(
            MouseButton button,
            float x,
            float y) override;

    private:
        const theme::Theme &appearance;
        std::string dateFormat;
        std::string timeFormat;
        DesktopBarConfiguration configuration;
        const bool localSession;
        std::optional<SessionActionSelection> availableSessionActions;
        std::vector<std::pair<DesktopBarItem, std::shared_ptr<ui::Widget>>> items;

        void updateItems();
        void showItemMenu(
            DesktopBarItem item,
            float x,
            float y);
    };
}
