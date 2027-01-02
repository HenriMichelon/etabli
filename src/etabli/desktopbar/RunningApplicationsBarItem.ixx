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

export module etabli.app.running_applications_bar_item;

import std;
import etabli.app.theme;
import etabli.running_applications;
import etabli.ui.button;
import etabli.ui.menu;
import etabli.ui.text;
import etabli.window_backend;

export namespace etabli {
    class RunningApplicationsBarItem : public ui::Button {
    public:
        RunningApplicationsBarItem(const theme::Theme &appearance);

    protected:
        void onAttach() override;
        void onDetach() override;

    private:
        const theme::Theme &appearance;
        std::shared_ptr<ui::Text> applicationsLabel;
        std::weak_ptr<ui::PopupMenu> applicationsPopup;
        std::optional<std::vector<RunningApplication>> applications;
        std::optional<std::chrono::sys_seconds> lastUpdate;
        std::optional<std::uint64_t> toplevelRevision;
        std::vector<SessionToplevel> toplevels;

        void updateApplications();
        std::vector<std::string> getLabels() const;
        void populateApplications(ui::MenuBox &menu) const;
        void openApplications();
    };
}
