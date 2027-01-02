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

module etabli.ui.style_material;

import etabli.types;
import etabli.utils;
import etabli.ui.check_widget;
import etabli.ui.floating_window;
import etabli.ui.tooltip;

namespace etabli::ui {

    bool StyleMaterial::tracksMouseHover(const Widget &widget) const {
        return widget.getType() == Widget::BUTTON || widget.getType() == Widget::TOGGLEBUTTON;
    }

    void StyleMaterial::resize(
        Widget &widget,
        Rect &rect,
        UIResource &resources) {
        StyleBase::resize(widget, rect, resources);
        if (widget.getType() == Widget::BOX && widget.getParent() == nullptr) {
            constexpr auto innerEdge = ROOT_BOX_OUTLINE_INSET + OUTLINE_WIDTH;
            widget.setHBorder(std::max(widget.getHBorder(), innerEdge - widget.getPadding()));
        }
    }

    void StyleMaterial::updateColorOptions() {
        primary = extractColor("color_primary", DEFAULT_ACCENT);
        onPrimary = extractColor("color_on_primary", DEFAULT_ON_ACCENT);
        surface = extractColor("color_surface", DEFAULT_SURFACE);
        surfaceContainer = extractColor("color_surface_container", DEFAULT_SHADOW_DARK);
        outline = extractColor("color_outline", DEFAULT_OUTLINE);
        outlineVariant = extractColor("color_outline_variant", DEFAULT_SHADOW_DARK);
        fgUp = extractColor("color_foreground_up", DEFAULT_SURFACE_HIGH);
        fgDown = extractColor("color_foreground_down", primary);
        button = extractColor("color_button", DEFAULT_BUTTON);
        focus = extractColor("color_focus", DEFAULT_BUTTON);
        selected = extractColor("color_selected", primary.withAlpha(0.30f));
        highlight = extractColor("color_highlight", DEFAULT_TEXT.withAlpha(HOVER_OPACITY));
        cursor = extractColor("color_cursor", primary);
        textColor = extractColor("color_text", DEFAULT_TEXT);
        shadowDark = extractColor("color_shadow_dark", outlineVariant);
        shadowBright = extractColor("color_shadow_bright", DEFAULT_SHADOW_LIGHT);
        checkMarkColor = extractColor("color_check_mark", DEFAULT_CHECK_MARK);
        treeLines = extractColor("color_tree_lines", outlineVariant);
        gridLines = extractColor("color_grid_lines", outlineVariant);
    }

    void StyleMaterial::updateOptions() {
        Style::updateOptions();
        cornerRadius = extractSize("size_corner_radius", DEFAULT_CORNER_RADIUS);
        smallCornerRadius = extractSize("size_corner_radius_small", DEFAULT_SMALL_CORNER_RADIUS);
    }

    std::string StyleMaterial::containerResource() const { return "style=LOWERED"; }

    std::string StyleMaterial::separatorResource() const {
        return "height=1;style=FLAT;color=" + to_string(outlineVariant);
    }

    std::string StyleMaterial::scrollBarResource() const { return "style=FLAT;color=" + to_string(surfaceContainer); }

    std::string StyleMaterial::gripResource() const { return "style=FLAT;color=" + to_string(outline); }

    std::string StyleMaterial::checkMarkResource() const { return "style=FLAT;color=" + to_string(checkMarkColor); }

    std::string StyleMaterial::listBoxResource() const {
        const auto color = extractColor("color_list_background", Color{0, 0, 0, 0});
        return "style=LOWERED;color=" +
               to_string(color.a > 0.0f ? color : extractColor("color_panel", surfaceContainer));
    }

    Color StyleMaterial::markColor(
        const Widget &widget,
        const StyleResource &resources) const {
        if (resources.customColor) {
            return fade(resources.color, widget);
        }
        return fade(widget.isEnabled() ? shadowBright : textColor.withAlpha(DISABLED_OPACITY), widget);
    }

    Color StyleMaterial::iconColor(
        const Icon &widget,
        const StyleResource &resources) const {
        if (!widget.isEnabled()) {
            return textColor.withAlpha(DISABLED_OPACITY);
        }
        const auto color = widget.hasCustomColor() ? widget.getColor()
                                                   : (resources.customColor ? resources.color : textColor);
        return fade(color, widget);
    }

    Color StyleMaterial::disabledTextColor() const {
        return extractColor("color_text_disabled", textColor.withAlpha(DISABLED_OPACITY));
    }

    float StyleMaterial::radiusOf(
        const Rect &rect,
        const float radius) const {
        return std::max(0.0f, std::min(radius, std::min(rect.width, rect.height) / 2.0f));
    }

    void StyleMaterial::drawStateLayer(
        const Widget &widget,
        const Rect &rect,
        const float radius,
        Vector2DRenderer &renderer) const {
        if (!widget.isEnabled()) {
            return;
        }
        const auto opacity = widget.isPushed() ? PRESSED_OPACITY : (widget.isPointed() ? HOVER_OPACITY : 0.0f);
        if (opacity <= 0.0f) {
            return;
        }
        renderer.setPenColor(textColor.withAlpha(opacity * widget.getTransparency()));
        renderer.drawRoundedRect(rect, radiusOf(rect, radius));
    }

    void StyleMaterial::drawContainer(
        const Widget &widget,
        const Rect &rect,
        const StyleResource &resources,
        Vector2DRenderer &renderer,
        const Color &fill,
        const float radius) const {
        if ((rect.width <= 0.0f) || (rect.height <= 0.0f)) {
            return;
        }
        const auto r = radiusOf(rect, radius);
        if (widget.isDrawBackground()) {
            renderer.setPenColor(fade(resources.customColor ? resources.color : fill, widget));
            renderer.drawRoundedRect(rect, r);
        }
        const auto *parent = widget.getParent();
        const auto isPopupBackground = widget.getType() == Widget::BOX && parent != nullptr &&
                                       (parent->getType() == Widget::MENUBOX ||
                                        dynamic_cast<const Tooltip *>(parent) != nullptr ||
                                        (parent->getType() == Widget::DIALOG && widget.getWindow().isModal()));
        if (resources.style == StyleResource::LOWERED ||
            (isPopupBackground && resources.style == StyleResource::RAISED)) {
            renderer.setPenColor(fade(widget.isEnabled() ? outline : outlineVariant, widget));
            renderer.drawRoundedRect(rect, r, OUTLINE_WIDTH);
        }
    }

    void StyleMaterial::drawPanel(
        const Panel &widget,
        StyleResource &resources,
        Vector2DRenderer &renderer) const {
        if (!widget.isDrawBackground()) {
            return;
        }
        const auto isFloatingWindowBackground = widget.getParent() == nullptr && widget.isAttached() &&
                                                dynamic_cast<const FloatingWindow *>(&widget.getWindow()) != nullptr;
        const auto &background = isFloatingWindowBackground ? fgUp : surface;
        auto c = resources.customColor ? resources.color : background;
        c.a = widget.getTransparency();
        renderer.setPenColor(c);
        renderer.drawRect(widget.getRect());
    }

    void StyleMaterial::drawBox(
        const Widget &widget,
        const StyleResource &resources,
        Vector2DRenderer &renderer,
        const bool pushable) const {
        const auto &rect = widget.getRect();
        if ((rect.width < 4) || (rect.height < 4)) {
            return;
        }
        const auto *floatingWindow = widget.getType() == Widget::BOX && widget.isAttached()
                                         ? dynamic_cast<const FloatingWindow *>(&widget.getWindow())
                                         : nullptr;
        if (floatingWindow && floatingWindow->isFrameOutline(widget)) {
            renderer.setPenColor(fade(widget.isEnabled() ? outline : outlineVariant, widget));
            renderer.drawRoundedRect(rect, 0.0f, OUTLINE_WIDTH);
            return;
        }
        const auto fill = resources.style == StyleResource::LOWERED ? surfaceContainer : fgUp;
        if (widget.getType() == Widget::BOX && widget.getParent() == nullptr) {
            if (widget.isDrawBackground()) {
                renderer.setPenColor(fade(resources.customColor ? resources.color : fill, widget));
                renderer.drawRect(rect);
            }
            constexpr auto inset = ROOT_BOX_OUTLINE_INSET;
            if (rect.width > 2.0f * inset && rect.height > 2.0f * inset) {
                const Rect frame{rect.x + inset, rect.y + inset, rect.width - 2.0f * inset, rect.height - 2.0f * inset};
                renderer.setPenColor(fade(widget.isEnabled() ? outline : outlineVariant, widget));
                renderer.drawRoundedRect(frame, radiusOf(frame, cornerRadius), OUTLINE_WIDTH);
            }
            return;
        }
        drawContainer(widget, rect, resources, renderer, fill, cornerRadius);
        if (floatingWindow && floatingWindow->isTitleBar(widget)) {
            renderer.setPenColor(fade(outlineVariant, widget));
            renderer.drawLine({rect.x, rect.y}, {rect.x + rect.width, rect.y}, OUTLINE_WIDTH);
        }
        if (pushable) {
            drawStateLayer(widget, rect, cornerRadius, renderer);
        }
    }

    void StyleMaterial::drawLine(
        const Line &widget,
        const StyleResource &resources,
        Vector2DRenderer &renderer) const {
        renderer.setPenColor(fade(resources.customColor ? resources.color : outlineVariant, widget));
        const auto &rect = widget.getRect();
        if (widget.getLineStyle() == Line::HORIZ) {
            renderer.drawLine({rect.x, rect.y}, {rect.x + rect.width, rect.y});
        } else if (widget.getLineStyle() == Line::VERT) {
            renderer.drawLine({rect.x, rect.y}, {rect.x, rect.y + rect.height});
        }
    }

    void StyleMaterial::drawButton(
        const Button &widget,
        StyleResource &resources,
        Vector2DRenderer &renderer) const {
        const auto &rect = widget.getRect();
        if ((rect.width < 4) || (rect.height < 4)) {
            return;
        }
        const auto radius = rect.height / 2.0f;
        const auto fill = widget.isEnabled() ? button : textColor.withAlpha(PRESSED_OPACITY);
        drawContainer(widget, rect, resources, renderer, fill, radius);
        drawStateLayer(widget, rect, radius, renderer);
    }

    void StyleMaterial::drawToggleButton(
        ToggleButton &widget,
        StyleResource &resources,
        Vector2DRenderer &renderer) const {
        const auto checked = widget.getState() == CheckWidget::CHECK;
        const auto &rect = widget.getRect();
        if ((rect.width < 4) || (rect.height < 4)) {
            return;
        }
        const auto radius = rect.height / 2.0f;
        resources.style = checked ? StyleResource::LOWERED : StyleResource::FLAT;
        const auto fill = !widget.isEnabled() ? textColor.withAlpha(PRESSED_OPACITY)
                          : checked           ? surface.withAlpha(0.0f)
                                              : focus;
        drawContainer(widget, rect, resources, renderer, fill, radius);
        drawStateLayer(widget, rect, radius, renderer);
    }

    void StyleMaterial::drawRadioButton(
        const RadioButton &widget,
        const StyleResource &resources,
        Vector2DRenderer &renderer) const {
        constexpr float INNER_RADIUS_RATIO{0.45f};
        const auto &rect = widget.getRect();
        const auto radius = std::min(rect.height, rect.width * renderer.getAspectRatio()) / 2.0f;
        if (radius <= THICK_OUTLINE_WIDTH) {
            return;
        }
        const auto center = Point2D{rect.x + rect.width / 2.0f, rect.y + rect.height / 2.0f};
        const auto checked = widget.getState() == CheckWidget::CHECK;
        const auto accent = resources.customColor ? resources.color : primary;
        const auto color = !widget.isEnabled() ? textColor.withAlpha(DISABLED_OPACITY) : (checked ? accent : outline);
        if (widget.isEnabled() && widget.isPointed()) {
            renderer.setPenColor(textColor.withAlpha(HOVER_OPACITY * widget.getTransparency()));
            renderer.drawCircle(center, radius);
        }
        renderer.setPenColor(fade(color, widget));
        renderer.drawCircle(center, radius - THICK_OUTLINE_WIDTH / 2.0f, THICK_OUTLINE_WIDTH);
        if (checked) {
            renderer.drawCircle(center, radius * INNER_RADIUS_RATIO);
        }
    }

    void StyleMaterial::drawCheckBox(
        const CheckBox &widget,
        StyleResource &resources,
        Vector2DRenderer &renderer) const {
        const auto &rect = widget.getRect();
        if ((rect.width <= 0.0f) || (rect.height <= 0.0f)) {
            return;
        }
        const auto radius = radiusOf(rect, smallCornerRadius);
        const auto checked = widget.getState() == CheckWidget::CHECK;
        drawStateLayer(widget, rect, radius, renderer);
        if (checked) {
            const auto fill = widget.isEnabled() ? (resources.customColor ? resources.color : primary)
                                                 : textColor.withAlpha(DISABLED_OPACITY);
            renderer.setPenColor(fade(fill, widget));
            renderer.drawRoundedRect(rect, radius);
        } else {
            const auto border = widget.isEnabled() ? outline : textColor.withAlpha(DISABLED_OPACITY);
            renderer.setPenColor(fade(border, widget));
            renderer.drawRoundedRect(rect, radius, THICK_OUTLINE_WIDTH);
        }
        resources.style = StyleResource::FLAT;
    }

    void StyleMaterial::drawFrame(
        Frame &widget,
        StyleResource &resources,
        Vector2DRenderer &renderer) const {
        const auto &rect = widget.getRect();
        if ((rect.width < 4) || (rect.height < 4)) {
            return;
        }
        const auto radius = radiusOf(rect, cornerRadius);
        const auto border = resources.customColor ? resources.color : outlineVariant;
        const auto barHeight = widget.getTitle().empty() ? 0.0f : std::min(rect.height, frameTitleBarHeight(widget));

        if (barHeight > 0.0f) {
            const auto barBottom = rect.y + rect.height - barHeight;
            const auto barRadius = std::min(radius, barHeight / 2.0f);
            renderer.setPenColor(fade(button, widget));
            renderer.drawRoundedRect({rect.x, barBottom, rect.width, barHeight}, barRadius);
            renderer.drawRect({rect.x, barBottom, rect.width, barRadius});
            renderer.setPenColor(fade(border, widget));
            renderer.drawLine({rect.x, barBottom}, {rect.x + rect.width, barBottom});
        }

        renderer.setPenColor(fade(border, widget));
        renderer.drawRoundedRect(rect, radius, OUTLINE_WIDTH);
        if (barHeight <= 0.0f) {
            return;
        }

        float fw, fh;
        widget.getFont()
            ->getSize(widget.getTitle(), widget.getFontScale(), fw, fh, widget.getEffectiveLayoutDirection());
        fw /= widget.getAspectRatio();
        if (rect.width < (fw + DEFAULT_FRAME_TITLE_OFFSET * 2.0f)) {
            return;
        }
        renderer.setPenColor(widget.getTitleColor().withAlpha(widget.getTransparency()));
        renderer.drawText(
            widget.getTitle(),
            *widget.getFont(),
            widget.getFontScale(),
            widget.getEffectiveLayoutDirection() == TextDirection::RTL
                ? rect.x + widget.getWidth() - DEFAULT_FRAME_TITLE_OFFSET - fw
                : rect.x + DEFAULT_FRAME_TITLE_OFFSET,
            rect.y + rect.height - barHeight + (barHeight - fh) / 2.0f,
            widget.getEffectiveLayoutDirection());
    }

    void StyleMaterial::drawProgressBar(
        const ProgressBar &widget,
        const StyleResource &resources,
        Vector2DRenderer &renderer) const {
        const auto ratio = progressBarRatio(widget);
        if (ratio < 0.0f) {
            return;
        }
        const auto track = progressBarTrack(widget);
        if ((track.width <= 0.0f) || (track.height <= 0.0f)) {
            return;
        }
        const auto vertical = widget.getOrientation() == ProgressBar::VERTICAL;
        const auto radius = radiusOf(track, cornerRadius);
        const auto indicator = Rect{
            track.x,
            track.y,
            vertical ? track.width : track.width * ratio,
            vertical ? track.height * ratio : track.height};
        if ((indicator.width > 0.0f) && (indicator.height > 0.0f)) {
            renderer.setPenColor(fade(resources.customColor ? resources.color : primary, widget));
            renderer.drawRoundedRect(indicator, radiusOf(indicator, radius));
        }
        drawProgressBarText(widget, renderer, textColor);
    }

    void StyleMaterial::drawTabBar(
        const TabBar &widget,
        const StyleResource &resources,
        Vector2DRenderer &renderer) const {
        const auto &rect = widget.getRect();
        if ((rect.width < 4) || (rect.height < 4)) {
            return;
        }
        const auto onTop = widget.getPlacement() == TabPlacement::TOP;
        if (widget.isDrawBackground()) {
            renderer.setPenColor(fade(resources.customColor ? resources.color : surface, widget));
            renderer.drawRect(rect);
        }
        const auto lineY = onTop ? rect.y : rect.y + rect.height - 1;
        renderer.setPenColor(fade(outlineVariant, widget));
        renderer.drawLine({rect.x, lineY}, {rect.x + rect.width - 1, lineY});
        for (int32 index = 0; index < widget.getCount(); index++) {
            if (!widget.getTabs()[index].row->isVisible()) {
                continue;
            }
            const auto &tabRect = widget.getTabs()[index].row->getRect();
            const auto x = tabRect.x;
            const auto w = tabRect.width - 1;
            if (w < 2) {
                continue;
            }
            const auto tab = Rect{x, rect.y, w, rect.height - 1};
            if (widget.isEnabled() && (index == widget.getPointed())) {
                renderer.setPenColor(textColor.withAlpha(HOVER_OPACITY * widget.getTransparency()));
                renderer.drawRect(tab);
            }
            if (index != widget.getSelected()) {
                continue;
            }
            const auto height = std::min(TAB_INDICATOR_HEIGHT, tab.height);
            renderer.setPenColor(fade(widget.isEnabled() ? primary : shadowDark, widget));
            renderer.drawRoundedRect(Rect{x, onTop ? tab.y : tab.y + tab.height - height, w, height}, height / 2.0f);
        }
    }

    void StyleMaterial::drawKnob(
        const Knob &widget,
        const StyleResource &resources,
        Vector2DRenderer &renderer) const {
        const auto radius = widget.getRadius();
        if (radius <= 0.0f) {
            return;
        }
        const auto center = widget.getCenter();
        const auto aspectRatio = widget.getAspectRatio();
        if (widget.isDrawBackground()) {
            const auto fill = widget.isEnabled() ? (resources.customColor ? resources.color : fgUp)
                                                 : textColor.withAlpha(PRESSED_OPACITY);
            renderer.setPenColor(fade(fill, widget));
            renderer.drawCircle({center.x, center.y}, radius);
        }
        if (resources.style != StyleResource::FLAT) {
            renderer.setPenColor(fade(outline, widget));
            renderer.drawCircle({center.x, center.y}, radius - OUTLINE_WIDTH / 2.0f, OUTLINE_WIDTH);
        }
        const auto accent = fade(widget.isEnabled() ? primary : textColor.withAlpha(DISABLED_OPACITY), widget);
        const auto marks = fade(widget.isEnabled() ? shadowBright : textColor.withAlpha(DISABLED_OPACITY), widget);
        renderer.setPenColor(accent);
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

    void StyleMaterial::drawSelection(
        const Selection &widget,
        const StyleResource &resources,
        Vector2DRenderer &renderer) const {
        if (!widget.isDrawBackground()) {
            return;
        }
        const auto &rect = widget.getRect();
        auto c = resources.customColor ? resources.color : focus;
        c.a *= widget.getTransparency();
        renderer.setPenColor(c);
        renderer.drawRoundedRect(rect, radiusOf(rect, smallCornerRadius));
    }

    void StyleMaterial::drawTextEdit(
        const TextEdit &widget,
        Vector2DRenderer &renderer) const {
        if (!widget.isFocused() || widget.isReadOnly()) {
            return;
        }
        if (widget.getTextBox() == nullptr) {
            return;
        }
        const auto h = widget.getTextBox()->getHeight();
        const auto l = widget.getCaretX();
        const auto t = widget.getTextBox()->getRect().y;
        renderer.setPenColor(cursor.withAlpha(widget.getTransparency()));
        renderer.drawLine({l, t}, {l, t + h}, THICK_OUTLINE_WIDTH);
    }

}
