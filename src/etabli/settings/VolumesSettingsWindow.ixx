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

export module etabli.app.volumes_settings_window;

import std;
import etabli.app.settings_window;
import etabli.app.storage_devices;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.ui.check_box;

export namespace etabli {
    class VolumesSettingsWindow : public SettingsWindow {
    public:
        VolumesSettingsWindow(
            Rect workspace,
            Rect rect,
            const theme::Theme &appearance);
        void setVolumes(
            const std::vector<StorageDevice> &volumes,
            const std::map<
                std::string,
                bool> &visibility);
        void setVolumeVisible(
            const std::string &id,
            bool visible);
        float getScrollPosition() const;
        void setScrollPosition(float position);

    protected:
        void onAttach() override;

    private:
        std::map<std::string, std::weak_ptr<ui::CheckBox>> checks;

        void updateScrollRange();
    };
}
