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

module etabli.ui.style_classic;

import std;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.types;
import etabli.ui.button;
import etabli.ui.check_box;
import etabli.ui.core;
import etabli.ui.frame;
import etabli.ui.knob;
import etabli.ui.line;
import etabli.ui.panel;
import etabli.ui.progress_bar;
import etabli.ui.radio_button;
import etabli.ui.style_resource;
import etabli.ui.tab_bar;
import etabli.ui.toggle_button;
import etabli.ui.check_widget;

namespace etabli::ui {

    void StyleClassic::drawPanel(
        const Panel &widget,
        StyleResource &resources,
        Vector2DRenderer &renderer) const {
        if (widget.isDrawBackground()) {
            auto c = resources.customColor ? resources.color : fgDown;
            c.a = widget.getTransparency();
            renderer.setPenColor(c);
            renderer.drawRect(widget.getRect());
        }
    }

    void StyleClassic::drawBox(
        const Widget &widget,
        const StyleResource &resources,
        Vector2DRenderer &renderer,
        const bool pressedBackground) const {
        if ((widget.getWidth() < 4) || (widget.getHeight() < 4)) {
            return;
        }
        const auto x = widget.getRect().x;
        const auto y = widget.getRect().y;
        const auto w = widget.getRect().width;
        const auto h = widget.getRect().height;
        if (widget.isDrawBackground()) {
            const auto background = resources.customColor ? resources.color : fgUp;
            renderer.setPenColor(
                fade(pressedBackground && getOption("color_shadow_deep").empty() ? fgDown : background, widget));
            renderer.drawRect(x, y, w, h);
        }
        if (resources.style != StyleResource::FLAT) {
            const auto &pixel = renderer.getPixelSize();
            const auto pixelWidth = static_cast<float>(pixel.x);
            const auto pixelHeight = static_cast<float>(pixel.y);
            if (w <= 2.0f * pixelWidth || h <= 2.0f * pixelHeight) {
                return;
            }
            auto sb = shadowBright;
            sb.a = widget.getTransparency();
            auto sd = shadowDark;
            sd.a = widget.getTransparency();
            const auto lowered = resources.style == StyleResource::LOWERED;
            const auto deepShadow = fade(extractColor("color_shadow_deep", shadowDark), widget);
            renderer.setPenColor(lowered ? sd : sb);
            renderer.drawRect(x, y + h - pixelHeight, w, pixelHeight);
            renderer.drawRect(x, y + pixelHeight, pixelWidth, h - 2.0f * pixelHeight);
            renderer.setPenColor(lowered ? sb : deepShadow);
            renderer.drawRect(x, y, w, pixelHeight);
            renderer.drawRect(x + w - pixelWidth, y + pixelHeight, pixelWidth, h - 2.0f * pixelHeight);
            if (!getOption("color_shadow_deep").empty() && w > 4.0f * pixelWidth && h > 4.0f * pixelHeight) {
                renderer.setPenColor(lowered ? deepShadow : sd);
                const auto innerX = lowered ? x + pixelWidth : x + w - 2.0f * pixelWidth;
                const auto innerY = lowered ? y + h - 2.0f * pixelHeight : y + pixelHeight;
                renderer.drawRect(x + pixelWidth, innerY, w - 2.0f * pixelWidth, pixelHeight);
                renderer.drawRect(innerX, y + 2.0f * pixelHeight, pixelWidth, h - 4.0f * pixelHeight);
            }
        }
    }

    void StyleClassic::drawLine(
        const Line &widget,
        const StyleResource &resource,
        Vector2DRenderer &renderer) const {
        const auto color = resource.customColor ? resource.color
                                                : (resource.style == StyleResource::RAISED ? shadowDark : shadowBright);
        const auto &rect = widget.getRect();
        const auto &pixel = renderer.getPixelSize();
        renderer.setPenColor(fade(color, widget));
        if (widget.getLineStyle() == Line::HORIZ) {
            renderer.drawRect(rect.x, rect.y, rect.width, std::min(rect.height, static_cast<float>(pixel.y)));
        } else if (widget.getLineStyle() == Line::VERT) {
            renderer.drawRect(rect.x, rect.y, std::min(rect.width, static_cast<float>(pixel.x)), rect.height);
        }
    }

    void StyleClassic::drawButton(
        const Button &widget,
        StyleResource &resource,
        Vector2DRenderer &renderer) const {
        resource.style = widget.isPushed() ? StyleResource::LOWERED : StyleResource::RAISED;
        drawBox(widget, resource, renderer, widget.isPushed());
    }

    void StyleClassic::drawToggleButton(
        ToggleButton &widget,
        StyleResource &resources,
        Vector2DRenderer &renderer) const {
        const auto checked = widget.getState() == CheckWidget::CHECK;
        resources.style = checked ? StyleResource::LOWERED : StyleResource::RAISED;
        drawBox(widget, resources, renderer, checked);
    }

    void StyleClassic::drawRadioButton(
        const RadioButton &widget,
        const StyleResource &resources,
        Vector2DRenderer &renderer) const {
        constexpr float BORDER_WIDTH{1.0f};
        constexpr float INNER_RADIUS_RATIO{0.5f};
        const auto &rect = widget.getRect();
        const auto radius = std::min(rect.height, rect.width * renderer.getAspectRatio()) / 2.0f;
        if (radius <= BORDER_WIDTH) {
            return;
        }
        const auto center = Point2D{rect.x + rect.width / 2.0f, rect.y + rect.height / 2.0f};
        const auto background = fade(
            widget.isEnabled() ? (resources.customColor ? resources.color : fgUp) : shadowDark,
            widget);
        auto border = shadowDark;
        border.a = widget.getTransparency();
        const auto inner = fade(widget.getState() == CheckWidget::CHECK ? fgDown : background, widget);
        if (widget.isDrawBackground()) {
            renderer.setPenColor(background);
            renderer.drawCircle(center, radius);
        }
        renderer.setPenColor(border);
        renderer.drawCircle(center, radius, BORDER_WIDTH);
        renderer.setPenColor(inner);
        renderer.drawCircle(center, radius * INNER_RADIUS_RATIO);
    }

    void StyleClassic::drawCheckBox(
        const CheckBox &widget,
        StyleResource &resources,
        Vector2DRenderer &renderer) const {
        resources.style = StyleResource::LOWERED;
        drawBox(widget, resources, renderer, false);
    }

    void StyleClassic::drawFrame(
        Frame &widget,
        StyleResource &resources,
        Vector2DRenderer &renderer) const {
        const auto &rect = widget.getRect();
        if ((rect.width < 4) || (rect.height < 4)) {
            return;
        }
        const auto l = rect.x;
        const auto b = rect.y;
        const auto w = rect.width;
        const auto h = rect.height;
        const auto &pixel = renderer.getPixelSize();
        const auto px = std::min(w / 2.0f, static_cast<float>(pixel.x));
        const auto py = std::min(h / 2.0f, static_cast<float>(pixel.y));
        auto sb = shadowBright;
        sb.a = widget.getTransparency();
        auto sd = shadowDark;
        sd.a = widget.getTransparency();
        auto c1 = sb;
        auto c2 = sd;
        switch (resources.style) {
        case StyleResource::RAISED:
            c1 = sb;
            c2 = sd;
            break;
        case StyleResource::LOWERED:
            c1 = sd;
            c2 = sb;
            break;
        case StyleResource::FLAT:
            c1 = sd;
            c2 = sd;
            break;
        }

        const auto barHeight = widget.getTitle().empty() ? 0.0f : std::min(h, frameTitleBarHeight(widget));
        if (barHeight <= 0.0f) {
            renderer.setPenColor(c2);
            renderer.drawRect(l, b + h - py, w, py);
            renderer.drawRect(l, b + py, px, h - 2.0f * py);
            renderer.setPenColor(c1);
            renderer.drawRect(l + w - px, b + py, px, h - 2.0f * py);
            renderer.drawRect(l, b, w, py);
            return;
        }

        const auto barBottom = b + h - barHeight;
        renderer.setPenColor(fade(button, widget));
        renderer.drawRect({l, barBottom, w, barHeight});
        const auto titlePixelHeight = std::min(py, barHeight / 2.0f);
        const auto titleSideHeight = barHeight - 2.0f * titlePixelHeight;
        renderer.setPenColor(sb);
        renderer.drawRect(l, b + h - titlePixelHeight, w, titlePixelHeight);
        renderer.drawRect(l, barBottom + titlePixelHeight, px, titleSideHeight);
        renderer.setPenColor(sd);
        renderer.drawRect(l, barBottom, w, titlePixelHeight);
        renderer.drawRect(l + w - px, barBottom + titlePixelHeight, px, titleSideHeight);

        float fw, fh;
        widget.getFont()
            ->getSize(widget.getTitle(), widget.getFontScale(), fw, fh, widget.getEffectiveLayoutDirection());
        fw /= widget.getAspectRatio();
        renderer.setPenColor(widget.getTitleColor().withAlpha(widget.getTransparency()));
        renderer.drawText(
            widget.getTitle(),
            *widget.getFont(),
            widget.getFontScale(),
            widget.getEffectiveLayoutDirection() == TextDirection::RTL
                ? l + widget.getWidth() - DEFAULT_FRAME_TITLE_OFFSET - fw
                : l + DEFAULT_FRAME_TITLE_OFFSET,
            barBottom + (barHeight - fh) / 2.0f,
            widget.getEffectiveLayoutDirection());

        // The body of the frame, below the bar
        if (barBottom > b) {
            const auto bottomHeight = std::min(py, barBottom - b);
            const auto sideHeight = barBottom - b - bottomHeight;
            renderer.setPenColor(c2);
            renderer.drawRect(l, b + bottomHeight, px, sideHeight);
            renderer.setPenColor(c1);
            renderer.drawRect(l + w - px, b + bottomHeight, px, sideHeight);
            renderer.drawRect(l, b, w, bottomHeight);
        }
    }

    void StyleClassic::drawProgressBar(
        const ProgressBar &widget,
        const StyleResource &resources,
        Vector2DRenderer &renderer) const {
        const auto ratio = progressBarRatio(widget);
        if (ratio < 0.0f) {
            return;
        }
        const auto track = progressBarTrack(widget);
        auto c = resources.customColor ? resources.color : fgUp;
        c.a = widget.getTransparency();
        renderer.setPenColor(c);
        if (widget.getOrientation() == ProgressBar::VERTICAL) {
            renderer.drawRect(track.x, track.y, track.width, track.height * ratio);
        } else {
            renderer.drawRect(track.x, track.y, track.width * ratio, track.height);
        }
        drawProgressBarText(widget, renderer, textColor);
    }

    void StyleClassic::drawTabBar(
        const TabBar &widget,
        const StyleResource &resources,
        Vector2DRenderer &renderer) const {
        constexpr float INSET{2.0f};
        const auto &rect = widget.getRect();
        if ((rect.width < 4) || (rect.height < 4)) {
            return;
        }
        auto sb = shadowBright;
        sb.a = widget.getTransparency();
        auto sd = shadowDark;
        sd.a = widget.getTransparency();
        const auto onTop = widget.getPlacement() == TabPlacement::TOP;
        const auto &pixel = renderer.getPixelSize();
        const auto px = static_cast<float>(pixel.x);
        const auto py = std::min(rect.height, static_cast<float>(pixel.y));
        const auto lineY = onTop ? rect.y : rect.y + rect.height - py;
        const auto lineEnd = rect.x + rect.width;
        if (!getOption("color_tab_bar").empty()) {
            renderer.setPenColor(fade(extractColor("color_tab_bar", fgUp), widget));
            renderer.drawRect(rect);
        }
        renderer.setPenColor(onTop ? sb : sd);
        if (const auto selected = widget.getSelected();
            selected == TabBar::NO_TAB || !widget.getTabs()[selected].row->isVisible()) {
            renderer.drawRect(rect.x, lineY, rect.width, py);
        } else {
            const auto &selectedRect = widget.getTabs()[selected].row->getRect();
            const auto left = std::max(rect.x, selectedRect.x);
            const auto right = std::clamp(selectedRect.x + selectedRect.width - px, rect.x, lineEnd);
            if (left > rect.x) {
                renderer.drawRect(rect.x, lineY, std::min(left, lineEnd) - rect.x, py);
            }
            if (right < lineEnd) {
                renderer.drawRect(right, lineY, lineEnd - right, py);
            }
        }
        for (int32 index = 0; index < widget.getCount(); index++) {
            if (!widget.getTabs()[index].row->isVisible()) {
                continue;
            }
            const auto &tabRect = widget.getTabs()[index].row->getRect();
            const auto selected = index == widget.getSelected();
            const auto inset = selected ? 0.0f : INSET;
            const auto x = tabRect.x;
            const auto w = tabRect.width - px;
            const auto y = rect.y + (onTop ? inset : 0.0f);
            const auto h = rect.height - inset;
            if (w <= 2.0f * px || h <= py) {
                continue;
            }
            if (widget.isDrawBackground()) {
                const auto c = !widget.isEnabled() ? shadowDark
                               : selected          ? extractColor(
                                                         "color_tab_selected",
                                                         resources.customColor ? resources.color : fgDown)
                                          : (index == widget.getPointed() ? extractColor("color_tab_hover", highlight)
                                                                          : extractColor("color_tab_inactive", fgUp));
                renderer.setPenColor(fade(c, widget));
                renderer.drawRect(x, y, w, h);
            }
            const auto edgeY = onTop ? y + h - py : y;
            const auto sideY = onTop ? y : y + py;
            renderer.setPenColor(sb);
            renderer.drawRect(x, sideY, px, h - py);
            renderer.setPenColor(onTop ? sb : sd);
            renderer.drawRect(x, edgeY, w, py);
            renderer.setPenColor(fade(extractColor("color_shadow_deep", shadowDark), widget));
            renderer.drawRect(x + w - px, sideY, px, h - py);
            if (!getOption("color_shadow_deep").empty()) {
                renderer.setPenColor(sd);
                renderer.drawRect(x + w - 2.0f * px, sideY, px, h - py);
            }
        }
    }

    void StyleClassic::drawDiscRelief(
        Vector2DRenderer &renderer,
        const Point2D &center,
        const float radius,
        const float aspectRatio,
        const float width,
        const Color &bright,
        const Color &dark) {
        constexpr auto PI = std::numbers::pi_v<float>;
        constexpr uint32 SEGMENTS{24};
        const auto middle = radius - width / 2.0f;
        if (middle <= 0.0f) {
            return;
        }
        constexpr auto step = PI / static_cast<float>(SEGMENTS);
        const auto cx = static_cast<float>(center.x);
        const auto cy = static_cast<float>(center.y);
        for (auto half = 0u; half < 2; ++half) {
            renderer.setPenColor(half == 0 ? bright : dark);
            const auto from = PI / 4.0f + static_cast<float>(half) * PI;
            for (auto segment = 0u; segment < SEGMENTS; ++segment) {
                const auto start = from + static_cast<float>(segment) * step;
                const auto end = start + step;
                renderer.drawLine(
                    {cx + middle * std::cos(start) / aspectRatio, cy + middle * std::sin(start)},
                    {cx + middle * std::cos(end) / aspectRatio, cy + middle * std::sin(end)},
                    width);
            }
        }
    }

    void StyleClassic::drawKnob(
        const Knob &widget,
        const StyleResource &resources,
        Vector2DRenderer &renderer) const {
        constexpr float RELIEF_WIDTH{2.0f};
        const auto radius = widget.getRadius();
        if (radius <= 0.0f) {
            return;
        }
        const auto center = widget.getCenter();
        const auto aspectRatio = widget.getAspectRatio();
        if (widget.isDrawBackground()) {
            const auto background = fade(
                widget.isEnabled() ? (resources.customColor ? resources.color : button) : shadowDark,
                widget);
            renderer.setPenColor(background);
            renderer.drawCircle({center.x, center.y}, radius);
        }
        if (resources.style != StyleResource::FLAT) {
            auto sb = shadowBright;
            sb.a = widget.getTransparency();
            auto sd = shadowDark;
            sd.a = widget.getTransparency();
            const auto lowered = resources.style == StyleResource::LOWERED;
            drawDiscRelief(
                renderer,
                {center.x, center.y},
                radius,
                aspectRatio,
                RELIEF_WIDTH,
                lowered ? sd : sb,
                lowered ? sb : sd);
        }
        const auto marks = fade(widget.isEnabled() ? textColor : shadowDark, widget);
        renderer.setPenColor(marks);
        const auto angle = widget.angleOf(widget.getValue());
        renderer.drawLine(
            widget.pointAt(angle, radius * widget.getCursorStart()),
            widget.pointAt(angle, radius * widget.getCursorEnd()),
            widget.getCursorWidth());
        if (!widget.areTicksVisible() && !widget.areLabelsVisible()) {
            return;
        }
        const auto ticksRadius = widget.getTicksRadius();
        const auto labelsRadius = widget.getLabelsRadius();
        const auto tickLength = widget.getTickLength();
        for (auto index = 0u; index <= widget.getDivisions(); ++index) {
            const auto tickAngle = widget.angleOf(widget.valueOfTick(index));
            if (widget.areTicksVisible()) {
                renderer.setPenColor(marks);
                renderer.drawLine(
                    widget.pointAt(tickAngle, ticksRadius),
                    widget.pointAt(tickAngle, ticksRadius + tickLength),
                    widget.getTickWidth());
            }
            if (widget.areLabelsVisible()) {
                const auto label = widget.labelOfTick(index);
                float tw, th;
                widget.getFont()->getSize(label, widget.getFontScale(), tw, th);
                const auto position = widget.pointAt(tickAngle, labelsRadius);
                renderer.setPenColor(marks);
                renderer.drawText(
                    label,
                    *widget.getFont(),
                    widget.getFontScale(),
                    static_cast<float>(position.x) - tw / aspectRatio / 2.0f,
                    static_cast<float>(position.y) - th / 2.0f);
            }
        }
    }

}
