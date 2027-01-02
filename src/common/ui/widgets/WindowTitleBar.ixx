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

export module etabli.ui.window_title_bar;

import std;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.resources.svg;
import etabli.ui.box;
import etabli.ui.core;
import etabli.ui.panel;
import etabli.ui.text;

export namespace etabli::ui {
    struct WindowTitleBarStyle {
        std::string closeButtonResource;
        std::string closeIconResource;
        std::shared_ptr<SVG> closeIcon;
        float padding{};
        bool controlsUsePixels{};
    };

    class WindowTitleBar : public Box {
    public:
        static const Event<bool> OnCloseRequested;

        WindowTitleBar(
            std::string title,
            WindowTitleBarStyle style);

        void onAttach() override;
        void onDetach() override;
        void onResize() override;
        void eventAspectRatioChanged() override;
        void setTitle(const std::string &text);
        void setTitleColor(const Color &color);
        void addAction(
            const std::shared_ptr<Widget> &action,
            const std::string &resource);
        void sizeControl(const std::shared_ptr<Widget> &control);

    private:
        std::string title;
        WindowTitleBarStyle style;
        std::shared_ptr<Widget> closeButton;
        std::shared_ptr<Panel> captionArea;
        std::shared_ptr<Text> caption;
        std::vector<std::shared_ptr<Widget>> actions;
        std::vector<std::pair<std::weak_ptr<Widget>, float>> controls;
        int buttonPixels{};

        void layoutControls();
        void updateControlSize(
            Widget &control,
            float pixels) const;
    };
}
