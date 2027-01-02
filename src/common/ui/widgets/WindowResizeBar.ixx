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

export module etabli.ui.window_resize_bar;

import std;
import etabli.event_manager;
import etabli.resources.svg;
import etabli.ui.icon_svg;
import etabli.ui.panel;
import etabli.ui.resize_grip;
import etabli.ui.text;

export namespace etabli::ui {
    struct WindowResizeBarStyle {
        std::string backgroundResource;
        std::string gripResource;
        std::string gripIconResource;
        std::shared_ptr<SVG> gripIcon;
        float summaryPadding{};
        bool controlsUsePixels{};
    };

    class WindowResizeBar : public Panel {
    public:
        static const Event<float> OnHeightChanged;

        WindowResizeBar(WindowResizeBarStyle style);

        void onAttach() override;
        void onDetach() override;
        void eventAspectRatioChanged() override;
        float getPreferredHeight() const;
        bool containsGrip(
            float x,
            float y) const;
        void setSummary(const std::string &text);

    private:
        WindowResizeBarStyle style;
        std::shared_ptr<ResizeGrip> grip;
        std::shared_ptr<IconSVG> glyph;
        std::shared_ptr<Text> summary;
        float barHeight{};
        float gripSize{};
        float iconSize{};
        float preferredHeight{};

        void updateSize();
    };
}
