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

export module etabli.app.input_settings_window;

import std;
import etabli.app.settings_window;
import etabli.app.theme;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.platform.wayland.input_settings;
import etabli.timer;
import etabli.ui.check_box;
import etabli.ui.drop_down_list;
import etabli.ui.number_edit;
import etabli.ui.panel;
import etabli.ui.text;

export namespace etabli {
    class InputSettingsWindow : public SettingsWindow {
    private:
        WaylandInputSettings connection;
        std::string savedSelection;
        std::uint32_t selectedDevice{};
        std::vector<std::uint32_t> deviceIds;
        std::shared_ptr<Timer> pollTimer;
        std::shared_ptr<ui::DropDownList> deviceField;
        std::shared_ptr<ui::DropDownList> profileField;
        std::shared_ptr<ui::Text> status;
        std::array<std::shared_ptr<ui::Panel>, static_cast<std::size_t>(InputSetting::Count)> rows;
        std::array<std::shared_ptr<ui::NumberEdit>, 3> numbers;
        std::array<std::shared_ptr<ui::CheckBox>, 4> checks;
        InputSettingValues displayedValues;

        void poll();
        void updateControls(bool reset);
        void apply(
            InputSetting setting,
            int value);

    public:
        inline static constexpr Event<> OnSelectionChanged{};

        InputSettingsWindow(
            Rect workspace,
            Rect rect,
            std::string savedSelection,
            const theme::Theme &appearance);
        void onAttach() override;
        void onDetach() override;
        const std::string &getSelection() const { return savedSelection; }
    };
}
