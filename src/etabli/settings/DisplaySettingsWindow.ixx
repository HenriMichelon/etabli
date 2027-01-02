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

export module etabli.app.display_settings_window;

import std;
import etabli.app.settings_window;
import etabli.app.theme;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.platform.wayland.display_settings;
import etabli.timer;
import etabli.ui.button;
import etabli.ui.check_box;
import etabli.ui.confirm_dialog;
import etabli.ui.display_layout;
import etabli.ui.drop_down_list;
import etabli.ui.number_edit;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.ui.text_edit;

export namespace etabli {
    struct DisplaySettingsMode {
        int width{};
        int height{};
        int refresh{};
        bool advertised{};

        bool operator==(const DisplaySettingsMode &) const = default;
    };

    struct DisplaySettingsOutput {
        std::string name;
        std::string description;
        std::vector<DisplaySettingsMode> modes;
        DisplaySettingsMode mode;
        int x{};
        int y{};
        int transform{};
        float scale{1};
        bool enabled{};
        bool adaptiveSync{};
        bool primary{};
    };

    class DisplaySettingsWindow : public SettingsWindow {
    public:
        inline static constexpr Event<> OnSelectionChanged{};

        DisplaySettingsWindow(
            Rect workspace,
            Rect rect,
            std::string savedSelection,
            const theme::Theme &appearance);
        ~DisplaySettingsWindow() override;

        std::string getSelection() const;
        void onAttach() override;
        void onDetach() override;
        void showNewDisplay();

    private:
        WaylandDisplaySettings connection;
        std::string selectedOutput;
        std::string selectedProfile;
        std::vector<DisplaySettingsOutput> outputs;
        std::vector<DisplaySettingsMode> availableModes;
        std::vector<std::string> profileNames;
        std::string automaticProfile;
        std::optional<std::uint32_t> revision;
        bool preview{};
        std::chrono::steady_clock::time_point previewExpires;
        bool waiting{};
        bool dirty{};
        bool promptOnConnect{};
        std::size_t selection{};
        std::shared_ptr<Timer> pollTimer;
        std::shared_ptr<ui::DisplayLayout> layout;
        std::shared_ptr<ui::DropDownList> outputField;
        std::shared_ptr<ui::DropDownList> modeField;
        std::shared_ptr<ui::DropDownList> transformField;
        std::shared_ptr<ui::DropDownList> quickLayout;
        std::shared_ptr<ui::DropDownList> profileField;
        std::shared_ptr<ui::DropDownList> automaticField;
        std::shared_ptr<ui::NumberEdit> scaleField;
        std::shared_ptr<ui::TextEdit> profileName;
        std::shared_ptr<ui::CheckBox> enabledField;
        std::shared_ptr<ui::CheckBox> adaptiveField;
        std::shared_ptr<ui::CheckBox> primaryField;
        std::shared_ptr<ui::CheckBox> promptField;
        std::shared_ptr<ui::Text> status;
        std::shared_ptr<ui::ConfirmDialog> confirmation;
        std::shared_ptr<ui::Button> applyButton;

        void showConfirmation();
        void closeConfirmation();
        std::string getConfirmationMessage() const;
        void poll();
        void receive(const std::string &payload);
        void selectOutput(std::size_t index);
        void updateLayout();
        void updateControls();
        void applyQuickLayout(std::size_t index);
        void request(
            DisplaySettingsCommand command,
            const std::string &value = {},
            const std::string &other = {});
        void apply();
    };
}
