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

export module etabli.screenshot.window;

import std;
import etabli.screenshot.capture;
import etabli.app.theme;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.ui.form_window;
import etabli.ui.spin_box;
import etabli.resources.image;

export namespace etabli {
    class ScreenshotWindow : public ui::FormWindow {
    public:
        inline static constexpr Event<ScreenshotOptions> CAPTURE{};
        inline static constexpr Event<> RESTART{};

        ScreenshotWindow(
            Rect workspace,
            Rect rect,
            const theme::Theme &appearance,
            ScreenshotOptions options,
            std::filesystem::path image,
            bool failed);
        ~ScreenshotWindow() override;
        ScreenshotOptions getOptions() const;

    private:
        const theme::Theme &appearance;
        ScreenshotOptions options;
        std::filesystem::path image;
        std::shared_ptr<const Image> previewImage;
        std::shared_ptr<ui::SpinBox> delayField;
        bool failed;
        bool opened{};

        void onAttach() override;
    };
}
