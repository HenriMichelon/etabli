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

module etabli.ui.window_resize_bar;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.ui.alignment;
import etabli.ui.box;
import etabli.ui.core;
import etabli.ui.icon_svg;
import etabli.ui.panel;
import etabli.ui.resize_grip;
import etabli.ui.text;

namespace etabli::ui {
    constinit const Event<float> WindowResizeBar::OnHeightChanged{};

    WindowResizeBar::WindowResizeBar(WindowResizeBarStyle style) : style{std::move(style)} {}

    void WindowResizeBar::onAttach() {
        setDrawBackground(false);
        const auto background = create<Box>(style.backgroundResource, Alignment::FILL);
        barHeight = background->getRequestedHeight();
        grip = std::make_shared<ResizeGrip>();
        if (style.controlsUsePixels) {
            background->setOverlap(true);
            add(grip, Alignment::RIGHTCENTER, style.gripResource);
            const auto area = create<Panel>(Alignment::FILL);
            area->setDrawBackground(false);
            area->setPadding(style.summaryPadding);
            summary = area->create<Text>(Alignment::LEFTCENTER);
        } else {
            background->add(grip, Alignment::RIGHTCENTER, style.gripResource);
        }
        glyph = grip->create<IconSVG>(style.gripIconResource, Alignment::CENTER, style.gripIcon);
        gripSize = grip->getRequestedHeight();
        iconSize = glyph->getRequestedHeight();
        preferredHeight = barHeight;
        updateSize();
    }

    void WindowResizeBar::onDetach() {
        summary.reset();
        glyph.reset();
        grip.reset();
    }

    void WindowResizeBar::eventAspectRatioChanged() {
        updateSize();
        Panel::eventAspectRatioChanged();
    }

    float WindowResizeBar::getPreferredHeight() const { return preferredHeight; }

    bool WindowResizeBar::containsGrip(
        float x,
        float y) const {
        return grip && grip->isVisible() && grip->getRect().contains(x, y);
    }

    void WindowResizeBar::setSummary(const std::string &text) {
        if (summary) {
            summary->setText(text);
        }
    }

    void WindowResizeBar::updateSize() {
        if (!style.controlsUsePixels) {
            return;
        }
        const auto pixel = getRenderer().getPixelSize();
        if (pixel.x <= 0.0f || pixel.y <= 0.0f) {
            return;
        }
        grip->setSize(static_cast<float>(gripSize * pixel.x), static_cast<float>(gripSize * pixel.y));
        glyph->setSize(static_cast<float>(iconSize * pixel.x), static_cast<float>(iconSize * pixel.y));
        const auto height = static_cast<float>(barHeight * pixel.y);
        if (height != preferredHeight) {
            preferredHeight = height;
            ctx().events.push(OnHeightChanged, height, id);
        }
    }
}
