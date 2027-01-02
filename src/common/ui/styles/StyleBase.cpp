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

module etabli.ui.style_base;

import std;
import etabli.geometry_2d;
import etabli.resources.svg;
import etabli.types;
import etabli.utils;
import etabli.ui.core;
import etabli.ui.floating_window;
import etabli.ui.image;
import etabli.ui.list_box;
import etabli.ui.menu;
import etabli.ui.style_material;
import etabli.ui.tab_container;
import etabli.ui.tooltip;
import etabli.ui.style_resource;

namespace etabli::ui {

    void StyleBase::drawRuler(
        const Ruler &widget,
        const StyleResource &res,
        Vector2DRenderer &renderer) const {
        const auto &rect = widget.getRect();
        const auto aspect = renderer.getAspectRatio();
        if (aspect <= 0.0f) {
            return;
        }
        const auto horizontal = widget.getOrientation() == Ruler::HORIZONTAL;
        const auto length = (horizontal ? rect.width * aspect : rect.height) - 32.0f;
        if (length <= 0.0f) {
            return;
        }
        const auto point = [&](const float along, const float across) -> Point2D {
            return horizontal ? Point2D{rect.x + along / aspect, rect.y + rect.height * 0.5f + across}
                              : Point2D{rect.x + rect.width * 0.5f + across / aspect, rect.y + along};
        };
        const auto line =
            [&](const float along1, const float across1, const float along2, const float across2, const float width) {
                renderer.drawLine(point(along1, across1), point(along2, across2), width);
            };
        const auto &scaleColor = widget.getScaleColor();
        auto background = fade(widget.getBackgroundColor().value_or(res.customColor ? res.color : fgUp), widget);
        background.a *= 0.2f;
        renderer.setPenColor(background);
        renderer.drawRect(rect);
        renderer.setPenColor(fade(scaleColor.value_or(shadowDark), widget));
        line(16.0f, 0.0f, 16.0f + length, 0.0f, 1.0f);
        for (int i = 0; i <= 20; ++i) {
            const auto along = 16.0f + length * static_cast<float>(i) / 20.0f;
            const auto half = i % 5 == 0 ? 7.0f : 4.0f;
            line(along, -half, along, half, 1.0f);
        }
        renderer.setPenColor(fade(scaleColor.value_or(textColor), widget));
        const auto end = length + 24.0f;
        line(end, -4.0f, end, 4.0f, 1.5f);
        line(end - 4.0f, 0.0f, end + 4.0f, 0.0f, 1.5f);
        if (horizontal) {
            line(4.0f, 0.0f, 12.0f, 0.0f, 1.5f);
        } else {
            line(8.0f, -4.0f, 8.0f, 4.0f, 1.5f);
        }
        const auto selected = 16.0f + length * widget.getValueRatio();
        const auto corner = point(selected - 3.0f, -9.0f);
        renderer.setPenColor(fade(scaleColor.value_or(widget.isEnabled() ? focus : shadowDark), widget));
        renderer.drawRect({corner.x, corner.y, horizontal ? 6.0f / aspect : 18.0f / aspect, horizontal ? 18.0f : 6.0f});
    }

    Color StyleBase::fade(
        const Color &color,
        const Widget &widget) {
        return color.withAlpha(color.a - (1.0f - widget.getTransparency()));
    }

    void StyleBase::draw(
        const Widget &widget,
        UIResource &resources,
        Vector2DRenderer &renderer,
        const bool before) const {
        auto &original = static_cast<StyleResource &>(resources);
        if (!widget.isVisible()) {
            return;
        }
        const auto &rect = widget.getRect();
        auto visibleRect = rect;
        const auto fitsAxis = [](float start, float length, float childStart, float childLength) {
            const auto end = start + length;
            const auto magnitude = std::max({1.0f, std::abs(start), std::abs(end)});
            const auto tolerance = 4 * std::numeric_limits<float>::epsilon() * magnitude;
            return start - childStart <= tolerance && childStart + childLength - end <= tolerance;
        };
        for (const auto *p = widget.getParent(); p != nullptr; p = p->getParent()) {
            const auto &bounds = p->getRect();
            if (!fitsAxis(bounds.x, bounds.width, visibleRect.x, visibleRect.width) ||
                !fitsAxis(bounds.y, bounds.height, visibleRect.y, visibleRect.height)) {
                return;
            }
            if ((p->getType() == Widget::GRIDCELL) || (p->getType() == Widget::TEXTEDIT) ||
                (p->getType() == Widget::NUMBEREDIT)) {
                visibleRect = p->getRect();
            }
        }
        if (widget.isCustomDraw()) {
            widget.draw(resources, renderer, before);
            return;
        }
        std::optional<StyleResource> themedResource;
        if (!original.customColor) {
            std::optional<Color> color;
            switch (widget.getType()) {
            case Widget::BUTTON:
            case Widget::TOGGLEBUTTON:
                color = button;
                break;
            case Widget::PANEL: {
                const auto materialFloatingWindowBackground = widget.getParent() == nullptr && widget.isAttached() &&
                                                              dynamic_cast<const FloatingWindow *>(
                                                                  &widget.getWindow()) != nullptr &&
                                                              dynamic_cast<const StyleMaterial *>(this) != nullptr;
                if (!materialFloatingWindowBackground && !getOption("color_panel").empty()) {
                    color = extractColor("color_panel", fgDown);
                }
                break;
            }
            case Widget::RICHTEXTAREA:
                if (!getOption("color_rich_text_background").empty()) {
                    color = extractColor("color_rich_text_background", fgDown);
                }
                break;
            default:
                break;
            }
            if (color) {
                themedResource.emplace(original);
                themedResource->color = *color;
                themedResource->customColor = true;
            }
        }
        auto &res = themedResource ? *themedResource : original;
        if (before) {
            switch (widget.getType()) {
            case Widget::PANEL:
            case Widget::GRIDCELL:
            case Widget::TABCONTAINER:
            case Widget::FOLDABLECONTAINER:
            case Widget::COLORPICKER:
                drawPanel((Panel &)widget, res, renderer);
                break;
            case Widget::GRID:
            case Widget::BOX:
                drawBox(widget, res, renderer, false);
                break;
            case Widget::RADIALPIEMENU:
            case Widget::POPUP:
                // The children draw their own frames.
                break;
            case Widget::LINE:
                drawLine((Line &)widget, res, renderer);
                break;
            case Widget::BUTTON:
                drawButton((Button &)widget, res, renderer);
                break;
            case Widget::TOGGLEBUTTON:
                drawToggleButton((ToggleButton &)(CheckWidget &)widget, res, renderer);
                break;
            case Widget::RADIOBUTTON:
                drawRadioButton((const RadioButton &)(const CheckWidget &)widget, res, renderer);
                break;
            case Widget::CHECKBOX:
                drawCheckBox((const CheckBox &)(const CheckWidget &)widget, res, renderer);
                break;
            case Widget::CHECKMARK: {
                static const SVG CHECK_MARK{R"svg(
                        <svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100">
                            <path d="M22 45 L42 72 L78 25" fill="none" stroke="black"
                                  stroke-width="18" stroke-linecap="round" stroke-linejoin="round"/>
                        </svg>)svg"};
                renderer.setPenColor(
                    widget.isEnabled() && !res.customColor
                        ? fade(extractColor("color_check_mark", DEFAULT_CHECK_MARK), widget)
                        : markColor(widget, res));
                renderer.drawSVG(CHECK_MARK, rect);
            } break;
            case Widget::CROSSMARK: {
                static const SVG CROSS_MARK{R"svg(
                        <svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100">
                            <path d="M27 27 L73 73 M27 73 L73 27" fill="none" stroke="black"
                                  stroke-width="18" stroke-linecap="round"/>
                        </svg>)svg"};
                renderer.setPenColor(
                    widget.isEnabled() && !res.customColor
                        ? fade(extractColor("color_close_mark", DEFAULT_CLOSE_MARK), widget)
                        : markColor(widget, res));
                renderer.drawSVG(CROSS_MARK, rect);
            } break;
            case Widget::ARROW:
                drawArrow((const Arrow &)widget, res, renderer);
                break;
            case Widget::TEXT:
                drawText((Text &)widget, res, renderer);
                break;
            case Widget::FRAME:
                drawFrame((Frame &)widget, res, renderer);
                break;
            case Widget::IMAGE: {
                auto &pic = dynamic_cast<const Image &>(widget);
                if (pic.getImage()) {
                    renderer.setPenColor(pic.getColor());
                    renderer.drawImage(pic.getDrawingRect(), *pic.getImage());
                }
            } break;
            case Widget::ICONIMAGE:
                drawIconImage((const IconImage &)(const Icon &)widget, res, renderer);
                break;
            case Widget::ICONSVG:
                drawIconSVG((const IconSVG &)(const Icon &)widget, res, renderer);
                break;
            case Widget::SELECTION:
                drawSelection((const Selection &)widget, res, renderer);
                break;
            case Widget::RICHTEXTAREA:
                drawBox(widget, res, renderer, false);
                drawRichTextArea((const RichTextArea &)widget, renderer);
                break;
            case Widget::TABBAR:
                drawTabBar((const TabBar &)widget, res, renderer);
                break;
            case Widget::RULER:
                drawRuler(static_cast<const Ruler &>(widget), res, renderer);
                break;
            case Widget::COLORSLIDER:
                drawColorSlider((const ColorSlider &)widget, res, renderer);
                break;
            case Widget::COLORWHEEL:
                drawColorWheel((const ColorWheel &)widget, res, renderer);
                break;
            case Widget::KNOB:
                drawKnob((const Knob &)widget, res, renderer);
                break;
            default:
                break;
            }
        } else {
            switch (widget.getType()) {
            case Widget::TREEVIEW:
                drawTreeView((const TreeView &)widget, res, renderer);
                break;
            case Widget::NUMBEREDIT:
            case Widget::TEXTEDIT:
                drawTextEdit((TextEdit &)widget, renderer);
                break;
            case Widget::PROGRESSBAR:
                drawProgressBar((const ProgressBar &)widget, res, renderer);
                break;
            case Widget::GRID:
                drawGridLines((const Grid &)widget, renderer);
                break;
            default:
                break;
            }
        }
    }

    void StyleBase::addResource(
        Widget &widget,
        const std::string &resources) {
        const auto &res = std::make_shared<StyleResource>(resources);
        widget.setResource(res);
        widget.setSize(res->width, res->height);
        switch (widget.getType()) {
        case Widget::RULER:
        case Widget::RADIALPIEMENU:
            break;
        case Widget::SCROLLBAR:
            widget.setSize(
                res->width > 0 ? res->width : squareWidth(widget, scrollBarSize),
                res->height > 0 ? res->height : scrollBarSize);
            {
                const auto track = getOption("color_scroll_track");
                const auto thumb = getOption("color_scroll_thumb");
                static_cast<ScrollBar &>(widget).setResources(
                    track.empty() ? containerResource() : containerResource() + ";color=" + track,
                    thumb.empty() ? gripResource() : "style=RAISED;color=" + thumb);
            }
            break;
        case Widget::COLORSLIDER:
            static_cast<ColorSlider &>(widget).setResources("color=" + to_string(textColor));
            break;
        case Widget::SLIDER:
            static_cast<Slider &>(widget).setResources(containerResource(), gripResource(), buttonResource());
            break;
        case Widget::KNOB: {
            const auto size = res->height > 0 ? res->height : knobSize;
            widget.setSize(res->width > 0 ? res->width : squareWidth(widget, size), size);
            break;
        }
        case Widget::RADIOBUTTON: {
            const auto size = res->height > 0 ? res->height : radioButtonSize;
            widget.setSize(res->width > 0 ? res->width : squareWidth(widget, size), size);
            break;
        }
        case Widget::CHECKBOX: {
            const auto size = res->height > 0 ? res->height : checkBoxSize;
            widget.setSize(res->width > 0 ? res->width : squareWidth(widget, size), size);
            static_cast<CheckBox &>(widget).setResources(checkMarkResource());
            break;
        }
        case Widget::CHECKMARK:
        case Widget::CROSSMARK: {
            const auto size = res->height > 0 ? res->height : checkBoxSize;
            widget.setSize(res->width > 0 ? res->width : squareWidth(widget, size), size);
            break;
        }
        case Widget::TREEVIEW: {
            const auto arrow = getOption("color_tree_arrow");
            static_cast<TreeView &>(widget).setResources(
                treeViewResource(),
                scrollBarResource(),
                treeIndentResource() + (arrow.empty() ? "" : ";color=" + arrow),
                selectionResource(),
                highlightResource());
            if (!getOption("color_tree_background").empty()) {
                static_cast<TreeView &>(widget).getBox()->setDrawBackground(
                    extractColor("color_tree_background", Color{0, 0, 0, 0}).a > 0.0f);
            }
            break;
        }
        case Widget::MENU:
            static_cast<Menu &>(widget).setResources(separatorResource(), highlightResource());
            break;
        case Widget::MENUPANEL:
            static_cast<MenuPanel &>(widget).setResources(
                menuResource() + ";" + resources,
                separatorResource(),
                highlightResource());
            break;
        case Widget::MENUBOX:
            static_cast<MenuBox &>(widget).setResources(
                menuResource() + ";" + resources,
                separatorResource(),
                highlightResource());
            break;
        case Widget::TOOLTIP:
            static_cast<Tooltip &>(widget).setResources(resources);
            break;
        case Widget::TABBAR: {
            const auto arrow = getOption("color_scroll_arrow");
            static_cast<TabBar &>(widget).setResources(
                highlightResource(),
                buttonResource(),
                arrow.empty() ? "" : "color=" + arrow);
            break;
        }
        case Widget::DIALOG:
            static_cast<DialogBox &>(widget).setResources(
                menuResource() + ";" + resources,
                separatorResource(),
                buttonResource());
            break;
        case Widget::TABCONTAINER:
            static_cast<TabContainer &>(widget).setResources(res->customColor ? "color=" + to_string(res->color) : "");
            break;
        case Widget::FOLDABLECONTAINER: {
            const auto arrow = getOption("color_fold_arrow");
            static_cast<FoldableContainer &>(widget).setResources(
                buttonResource(),
                treeIndentResource() + (arrow.empty() ? "" : ";color=" + arrow));
            break;
        }
        case Widget::SPINBOX:
            static_cast<SpinBox &>(widget).setResources(
                textEditResource() + (res->customColor ? ";color=" + to_string(res->color) : ""));
            break;
        case Widget::SPINBUTTONS: {
            const auto parent = widget.getParent();
            const auto arrow = parent && parent->getType() == Widget::SCROLLBAR ? getOption("color_scroll_arrow")
                                                                                : std::string{};
            static_cast<SpinButtons &>(widget).setResources(buttonResource(), arrow.empty() ? "" : "color=" + arrow);
        } break;
        case Widget::DROPDOWNLIST:
            static_cast<DropDownList &>(widget).setResources(
                buttonResource() + (res->customColor ? ";color=" + to_string(res->color) : ""),
                "",
                menuResource());
            break;
        case Widget::COLORPICKERBUTTON:
            static_cast<ColorPickerButton &>(widget).setResources(buttonResource());
            break;
        case Widget::COLORPICKER:
            static_cast<ColorPicker &>(widget).setResources(containerResource());
            break;
        case Widget::NUMBEREDIT:
        case Widget::TEXTEDIT:
            static_cast<TextEdit &>(widget).setResources(textEditResource() + ";" + resources);
            break;
        case Widget::LISTBOX:
            static_cast<ListBox &>(widget).setResources(
                res->customColor ? containerResource() + ";color=" + to_string(res->color) : listBoxResource(),
                scrollBarResource(),
                selectionResource());
            break;
        case Widget::PROGRESSBAR:
            static_cast<ProgressBar &>(widget).setResources(containerResource());
            break;
        case Widget::RICHTEXTAREA:
            static_cast<RichTextArea &>(widget).setResources(scrollBarResource());
            break;
        case Widget::GRID:
            static_cast<Grid &>(widget).setResources("style=FLAT");
            break;
        case Widget::TABLE:
            static_cast<Table &>(widget).setResources(
                buttonResource(),
                res->customColor ? containerResource() + ";color=" + to_string(res->color) : containerResource(),
                sortArrowResource());
            break;
        case Widget::SCROLLCONTAINER:
            static_cast<ScrollContainer &>(widget).setResources(
                containerResource(),
                scrollBarResource(),
                scrollBarResource());
            break;
        default:
            break;
        }
    }

    void StyleBase::resize(
        Widget &widget,
        Rect &,
        UIResource &) {
        switch (widget.getType()) {
        case Widget::TEXTEDIT:
        case Widget::NUMBEREDIT:
            break;
        case Widget::RULER:
        case Widget::RADIALPIEMENU:
        case Widget::GRID:
            widget.setVBorder(0.0f);
            widget.setHBorder(0.0f);
            break;
        case Widget::BOX:
        case Widget::BUTTON:
        case Widget::LISTBOX:
        case Widget::SCROLLCONTAINER:
        case Widget::RICHTEXTAREA:
            widget.setVBorder(borderSize());
            widget.setHBorder(borderSize());
            break;
        case Widget::FRAME:
            widget.setHBorder(frameBorderSize());
            widget.setVBorder(frameTitleBarHeight(static_cast<Frame &>(widget)));
            break;
        default:
            break;
        }
    }

    std::string StyleBase::containerResource() const { return "style=LOWERED"; }

    std::string StyleBase::separatorResource() const { return "height=2;style=RAISED"; }

    std::string StyleBase::scrollBarResource() const { return "style=RAISED"; }

    std::string StyleBase::gripResource() const { return "style=FLAT;color=" + to_string(shadowBright); }

    std::string StyleBase::checkMarkResource() const { return "style=FLAT;color=" + to_string(checkMarkColor); }

    std::string StyleBase::treeIndentResource() const {
        return "width=" + std::to_string(treeIndentSize) + ";height=1";
    }

    std::string StyleBase::selectionResource() const { return "style=FLAT;color=" + to_string(focus); }

    std::string StyleBase::highlightResource() const { return "style=FLAT;color=" + to_string(highlight); }

    std::string StyleBase::buttonResource() const { return "style=RAISED;color=" + to_string(button); }

    std::string StyleBase::listBoxResource() const {
        const auto color = extractColor("color_list_background", Color{0, 0, 0, 0});
        return "style=LOWERED;color=" + to_string(color.a > 0.0f ? color : extractColor("color_panel", fgUp));
    }

    std::string StyleBase::textEditResource() const {
        return "style=LOWERED;color=" + to_string(extractColor("color_textedit_background", fgUp));
    }

    std::string StyleBase::treeViewResource() const {
        const auto color = getOption("color_tree_background");
        return containerResource() + (color.empty() ? "" : ";color=" + color);
    }

    std::string StyleBase::menuResource() const {
        return "style=RAISED;color=" + to_string(extractColor("color_menu", fgUp));
    }

    std::string StyleBase::sortArrowResource() const {
        return "width=" + std::to_string(sortArrowSize) + ";height=" + std::to_string(sortArrowSize);
    }

    Color StyleBase::markColor(
        const Widget &widget,
        const StyleResource &resources) const {
        const auto color = widget.isEnabled() ? (resources.customColor ? resources.color : shadowBright) : shadowDark;
        return fade(color, widget);
    }

    Color StyleBase::iconColor(
        const Icon &widget,
        const StyleResource &resources) const {
        if (!widget.isEnabled()) {
            return shadowDark;
        }
        const auto color = widget.hasCustomColor() ? widget.getColor()
                                                   : (resources.customColor ? resources.color : textColor);
        return fade(color, widget);
    }

    Color StyleBase::controlArrowColor(
        const Widget &widget,
        const StyleResource &resources) const {
        return fade(
            widget.isEnabled() ? (resources.customColor ? resources.color : textColor) : disabledTextColor(),
            widget);
    }

    void StyleBase::drawArrow(
        const Arrow &widget,
        const StyleResource &resources,
        Vector2DRenderer &renderer) const {
        // Entries follow Arrow::Orientation: right, left, up, down.
        static const SVG OUTLINED[]{
            SVG{R"svg(
                <svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100">
                    <path d="M38 22 L66 50 L38 78" fill="none" stroke="black"
                          stroke-width="18" stroke-linecap="round" stroke-linejoin="round"/>
                </svg>)svg"},
            SVG{R"svg(
                <svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100">
                    <path d="M62 22 L34 50 L62 78" fill="none" stroke="black"
                          stroke-width="18" stroke-linecap="round" stroke-linejoin="round"/>
                </svg>)svg"},
            SVG{R"svg(
                <svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100">
                    <path d="M22 62 L50 34 L78 62" fill="none" stroke="black"
                          stroke-width="18" stroke-linecap="round" stroke-linejoin="round"/>
                </svg>)svg"},
            SVG{R"svg(
                <svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100">
                    <path d="M22 38 L50 66 L78 38" fill="none" stroke="black"
                          stroke-width="18" stroke-linecap="round" stroke-linejoin="round"/>
                </svg>)svg"}};
        static const SVG FILLED[]{
            SVG{R"svg(
                <svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100">
                    <path d="M15 10 L85 50 L15 90 Z" fill="black"/>
                </svg>)svg"},
            SVG{R"svg(
                <svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100">
                    <path d="M85 10 L15 50 L85 90 Z" fill="black"/>
                </svg>)svg"},
            SVG{R"svg(
                <svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100">
                    <path d="M10 85 L50 15 L90 85 Z" fill="black"/>
                </svg>)svg"},
            SVG{R"svg(
                <svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100">
                    <path d="M10 15 L50 85 L90 15 Z" fill="black"/>
                </svg>)svg"}};
        const auto &rect = widget.getRect();
        const auto height = std::min(rect.height, rect.width * renderer.getAspectRatio());
        if (height <= 0.0f) {
            return;
        }
        const auto width = height / renderer.getAspectRatio();
        const auto area = Rect{
            rect.x + (rect.width - width) / 2.0f,
            rect.y + (rect.height - height) / 2.0f,
            width,
            height};
        auto orientation = Arrow::RIGHT;
        switch (widget.getOrientation()) {
        case Arrow::LEFT:
            orientation = Arrow::LEFT;
            break;
        case Arrow::UP:
            orientation = Arrow::UP;
            break;
        case Arrow::DOWN:
            orientation = Arrow::DOWN;
            break;
        default:
            break;
        }
        if (widget.getEffectiveLayoutDirection() == TextDirection::RTL) {
            if (orientation == Arrow::LEFT) {
                orientation = Arrow::RIGHT;
            } else if (orientation == Arrow::RIGHT) {
                orientation = Arrow::LEFT;
            }
        }
        renderer.setPenColor(controlArrowColor(widget, resources));
        renderer.drawSVG(widget.isFilled() ? FILLED[orientation] : OUTLINED[orientation], area);
    }

    Color StyleBase::textForeground(
        const Text &widget,
        const StyleResource &resources) const {
        if (!widget.isEnabled()) {
            return fade(disabledTextColor(), widget);
        }
        const auto base = widget.hasCustomTextColor() ? widget.getTextColor() : textColor;
        const auto role = widget.getColorRole();
        return fade(
            resources.customColor ? resources.color : (role.empty() ? base : extractColor("color_" + role, base)),
            widget);
    }

    void StyleBase::drawText(
        const Text &widget,
        const StyleResource &resources,
        Vector2DRenderer &renderer) const {
        if (const auto *box = widget.getParent(); box != nullptr) {
            if (const auto *edit = box->getParent(); (edit != nullptr) && ((edit->getType() == Widget::TEXTEDIT) ||
                                                                           (edit->getType() == Widget::NUMBEREDIT))) {
                const auto &textEdit = static_cast<const TextEdit &>(*edit);
                if (textEdit.getTextBox().get() == &widget) {
                    drawTextEditSelection(textEdit, renderer);
                }
            }
        }
        renderer.setPenColor(textForeground(widget, resources));
        auto x = widget.getRect().x;
        if (widget.getEffectiveLayoutDirection() == TextDirection::RTL) {
            const auto size = widget.getFont()->getSize(
                widget.getText(),
                widget.getFontScale(),
                widget.getEffectiveLayoutDirection());
            x += std::max(0.0f, widget.getWidth() - static_cast<float>(size.x) / widget.getAspectRatio());
        }
        if (widget.getParent()) {
            renderer.drawText(
                widget.getText(),
                *widget.getFont(),
                widget.getFontScale(),
                x,
                widget.getRect().y,
                widget.getParent()->getRect(),
                widget.getEffectiveLayoutDirection());
        } else {
            renderer.drawText(
                widget.getText(),
                *widget.getFont(),
                widget.getFontScale(),
                x,
                widget.getRect().y,
                widget.getEffectiveLayoutDirection());
        }
    }

    void StyleBase::drawRichTextArea(
        const RichTextArea &widget,
        Vector2DRenderer &renderer) const {
        const auto &client = widget.getClientRect();
        if ((client.width <= 0.0f) || (client.height <= 0.0f)) {
            return;
        }
        const auto top = client.y + client.height + widget.getScrollOffset();
        for (const auto &line : widget.getLines()) {
            const auto bottom = top - line.top - line.height;
            if (bottom > (client.y + client.height)) {
                continue;
            }
            if ((bottom + line.height) < client.y) {
                break;
            }
            if (widget.isLineSelected(line.logicalLine)) {
                const auto selectionBottom = std::max(bottom - RichTextArea::LINE_SPACING, client.y);
                const auto selectionTop = std::min(bottom + line.height, client.y + client.height);
                renderer.setPenColor(fade(selected, widget));
                renderer.drawRect({client.x, selectionBottom, client.width, selectionTop - selectionBottom});
            }
            for (const auto &chunk : line.chunks) {
                if (chunk.text.empty() || (chunk.font == nullptr)) {
                    continue;
                }
                const auto left = client.x + chunk.x;
                renderer.setPenColor(
                    widget.isEnabled() ? chunk.color.withAlpha(widget.getTransparency()) : disabledTextColor());
                renderer.drawText(chunk.text, *chunk.font, chunk.fontScale, left, bottom, client, chunk.direction);
                for (const auto &[decorate, position] :
                     {std::pair{chunk.underline, RichTextArea::UNDERLINE_POSITION},
                      std::pair{chunk.strike, RichTextArea::STRIKE_POSITION}}) {
                    if (!decorate) {
                        continue;
                    }
                    const auto y = bottom + chunk.height * position;
                    if ((y < client.y) || ((y + RichTextArea::DECORATION_THICKNESS) > (client.y + client.height))) {
                        continue;
                    }
                    renderer.drawRect({left, y, chunk.width, RichTextArea::DECORATION_THICKNESS});
                }
            }
        }
    }

    void StyleBase::drawIconImage(
        const IconImage &widget,
        const StyleResource &resources,
        Vector2DRenderer &renderer) const {
        if (widget.getImage() == nullptr) {
            return;
        }
        const auto area = widget.getDrawingRect(renderer.getAspectRatio());
        if ((area.width <= 0.0f) || (area.height <= 0.0f)) {
            return;
        }
        renderer.setPenColor(iconColor(widget, resources));
        renderer.drawImage(area, *widget.getImage());
    }

    void StyleBase::drawIconSVG(
        const IconSVG &widget,
        const StyleResource &resources,
        Vector2DRenderer &renderer) const {
        const auto &svg = widget.getSVG();
        if (!svg || svg->isEmpty()) {
            return;
        }
        const auto area = widget.getDrawingRect(renderer.getAspectRatio());
        if ((area.width <= 0.0f) || (area.height <= 0.0f)) {
            return;
        }
        renderer.setPenColor(iconColor(widget, resources));
        renderer.drawSVG(*svg, area, 0.0f, widget.isEnabled() && !widget.hasCustomColor() && !resources.customColor);
    }

    void StyleBase::drawGridLines(
        const Grid &widget,
        Vector2DRenderer &renderer) const {
        if (!widget.isGridVisible()) {
            return;
        }
        auto color = widget.hasGridColor() ? widget.getGridColor() : gridLines;
        renderer.setPenColor(fade(color, widget));
        const auto &bounds = widget.getRect();
        const auto &pixel = renderer.getPixelSize();
        const auto px = std::min(bounds.width, static_cast<float>(pixel.x));
        const auto py = std::min(bounds.height, static_cast<float>(pixel.y));
        const auto rightEdge = bounds.x + bounds.width - px;
        const auto topEdge = bounds.y + bounds.height - py;
        for (const auto &cell : widget.getCells()) {
            if (!cell->isVisible()) {
                continue;
            }
            const auto &rect = cell->getRect();
            if ((rect.width <= 0.0f) || (rect.height <= 0.0f)) {
                continue;
            }
            const auto right = rect.x + rect.width;
            const auto top = rect.y + rect.height;
            renderer.drawRect(rect.x, std::min(rect.y, topEdge), rect.width, py);
            renderer.drawRect(rect.x, std::min(top, topEdge), rect.width, py);
            renderer.drawRect(std::min(rect.x, rightEdge), rect.y, px, rect.height);
            renderer.drawRect(std::min(right, rightEdge), rect.y, px, rect.height);
        }
    }

    void StyleBase::drawTreeView(
        const TreeView &widget,
        const StyleResource &resources,
        Vector2DRenderer &renderer) const {
        const auto &box = widget.getBox();
        if ((box == nullptr) || widget.getItems().empty()) {
            return;
        }
        auto color = resources.customColor ? resources.color : treeLines;
        color.a = widget.getTransparency();
        renderer.setPenColor(color);
        drawTreeViewLines(widget.getItems(), nullptr, box->getRect(), renderer);
    }

    void StyleBase::drawTreeViewLines(
        const std::list<std::shared_ptr<TreeView::Item>> &items,
        const TreeView::Item *parent,
        const Rect &clip,
        Vector2DRenderer &renderer) const {
        const auto column = [](const TreeView::Item &item) {
            const auto &handle = item.handle == nullptr ? item.getRect() : item.handle->getRect();
            return handle.x + handle.width / 2.0f;
        };
        const auto middle = [](const Widget &widget) { return widget.getRect().y + widget.getRect().height / 2.0f; };
        const auto branch = [](const TreeView::Item &item) {
            const auto rtl = item.getEffectiveLayoutDirection() == TextDirection::RTL;
            if (!item.children.empty() && item.handle != nullptr) {
                return item.handle->getRect().x + (rtl ? item.handle->getWidth() : 0.0f);
            }
            const auto &rect = item.item == nullptr ? item.getRect() : item.item->getRect();
            return rect.x + (rtl ? rect.width : 0.0f);
        };
        auto displayed = std::vector<const TreeView::Item *>{};
        for (const auto &item : items) {
            if (item->isVisible()) {
                displayed.push_back(item.get());
            }
        }
        if ((parent != nullptr) && !displayed.empty()) {
            const auto x = column(*parent);
            drawClippedLine({x, parent->getRect().y}, {x, middle(*displayed.back())}, clip, renderer);
            for (const auto *item : displayed) {
                drawClippedLine({x, middle(*item)}, {branch(*item), middle(*item)}, clip, renderer);
            }
        }
        for (const auto *item : displayed) {
            if (item->expanded) {
                drawTreeViewLines(item->children, item, clip, renderer);
            }
        }
    }

    void StyleBase::drawClippedLine(
        const Point2D &start,
        const Point2D &end,
        const Rect &clip,
        Vector2DRenderer &renderer) {
        const auto &pixel = renderer.getPixelSize();
        const auto horizontal = start.y == end.y;
        const auto halfWidth = horizontal ? 0.0f : static_cast<float>(pixel.x) / 2.0f;
        const auto halfHeight = horizontal ? static_cast<float>(pixel.y) / 2.0f : 0.0f;
        const auto left = std::max(clip.x, static_cast<float>(std::min(start.x, end.x)) - halfWidth);
        const auto right = std::min(clip.x + clip.width, static_cast<float>(std::max(start.x, end.x)) + halfWidth);
        const auto bottom = std::max(clip.y, static_cast<float>(std::min(start.y, end.y)) - halfHeight);
        const auto top = std::min(clip.y + clip.height, static_cast<float>(std::max(start.y, end.y)) + halfHeight);
        if (left < right && bottom < top) {
            renderer.drawRect(left, bottom, right - left, top - bottom);
        }
    }

    void StyleBase::drawTextEditSelection(
        const TextEdit &widget,
        Vector2DRenderer &renderer) const {
        renderer.setPenColor(selected);
        for (const auto &rectangle : widget.getSelectionRects()) {
            renderer.drawRect(rectangle);
        }
    }

    void StyleBase::drawTextEdit(
        const TextEdit &widget,
        Vector2DRenderer &renderer) const {
        if (widget.isFocused() && !widget.isReadOnly() && widget.getTextBox() != nullptr) {
            const auto l = widget.getCaretX();
            const auto h = widget.getTextBox()->getHeight();
            const auto t = widget.getTextBox()->getRect().y - 2;
            const auto &pixel = renderer.getPixelSize();
            const auto px = static_cast<float>(pixel.x);
            const auto py = std::min(h / 2.0f, static_cast<float>(pixel.y));
            renderer.setPenColor(cursor);
            renderer.drawRect(l - 2, t, 5, py);
            renderer.drawRect(l - 2, t + h - py, 5, py);
            renderer.drawRect(l - px / 2.0f, t + py, px, h - 2.0f * py);
        }
    }

    void StyleBase::drawSelection(
        const Selection &widget,
        const StyleResource &resources,
        Vector2DRenderer &renderer) const {
        if (!widget.isDrawBackground()) {
            return;
        }
        auto c = resources.customColor ? resources.color : focus;
        c.a *= widget.getTransparency();
        renderer.setPenColor(c);
        renderer.drawRect(widget.getRect());
    }

    float StyleBase::frameTitleBarHeight(const Frame &widget) const {
        if (widget.getTitle().empty()) {
            return frameBorderSize();
        }
        float width, height;
        widget.getFont()->getSize(widget.getTitle(), widget.getFontScale(), width, height);
        return height + DEFAULT_FRAME_TITLE_BORDER * 2.0f;
    }

    float StyleBase::progressBarRatio(const ProgressBar &widget) {
        const auto range = widget.getMax() - widget.getMin();
        if (range <= 0.0f) {
            return -1.0f;
        }
        return (widget.getValue() - widget.getMin()) / range;
    }

    Rect StyleBase::progressBarTrack(const ProgressBar &widget) {
        const auto &r = widget.getRect();
        return Rect{
            r.x + widget.getHBorder(),
            r.y + widget.getVBorder(),
            r.width - widget.getHBorder() * 2,
            r.height - widget.getVBorder() * 2};
    }

    void StyleBase::drawProgressBarText(
        const ProgressBar &widget,
        Vector2DRenderer &renderer,
        const Color &color) const {
        if (widget.getDisplay() == ProgressBar::NONE) {
            return;
        }
        const auto ratio = progressBarRatio(widget);
        if (ratio < 0.0f) {
            return;
        }
        const auto text = widget.getDisplay() == ProgressBar::PERCENT
                              ? std::to_string(static_cast<int32>(ratio * 100.0f)) + "%"
                              : std::to_string(static_cast<int32>(widget.getValue()));
        float tw, th;
        widget.getFont()->getSize(text, widget.getFontScale(), tw, th);
        const auto &r = widget.getRect();
        renderer.setPenColor(color.withAlpha(widget.getTransparency()));
        renderer.drawText(
            text,
            *widget.getFont(),
            widget.getFontScale(),
            r.x + (r.width - tw) / 2,
            r.y + (r.height - th) / 2);
    }

    void StyleBase::drawColorSlider(
        const ColorSlider &widget,
        const StyleResource &,
        Vector2DRenderer &renderer) const {
        const auto &rect = widget.getTrackRect();
        if ((rect.width <= 0.0f) || (rect.height <= 0.0f)) {
            return;
        }
        const auto horizontal = widget.getSliderType() == Slider::HORIZONTAL;
        const auto steps = std::max(1u, widget.getSteps());
        const auto size = (horizontal ? rect.width : rect.height) / static_cast<float>(steps);
        for (auto step = 0u; step < steps; ++step) {
            const auto color = widget.colorAt((static_cast<float>(step) + 0.5f) / static_cast<float>(steps));
            renderer.setPenColor(fade(color, widget));
            const auto offset = static_cast<float>(step) * size;
            if (horizontal) {
                renderer.drawRect(rect.x + offset, rect.y, size, rect.height);
            } else {
                renderer.drawRect(rect.x, rect.y + offset, rect.width, size);
            }
        }
    }

    void StyleBase::drawColorWheel(
        const ColorWheel &widget,
        const StyleResource &resources,
        Vector2DRenderer &renderer) const {
        const auto radius = widget.getRadius();
        if (radius <= 0.0f) {
            return;
        }
        const auto center = widget.getCenter();
        const auto aspectRatio = widget.getAspectRatio();
        const auto rings = std::max(1u, widget.getRings());
        const auto segments = std::max(3u, widget.getSegments());
        constexpr auto TWO_PI = std::numbers::pi_v<float> * 2.0f;
        constexpr auto MIN_ARC_RATIO{1.5f};
        constexpr auto MIN_SEGMENTS{6u};
        constexpr auto OVERLAP{1.5f};
        const auto ringWidth = radius / static_cast<float>(rings);
        const auto width = ringWidth + OVERLAP;
        const auto cap = width / 2.0f;
        const auto transparency = 1.0f - widget.getTransparency();
        for (auto ring = rings; ring > 0; --ring) {
            const auto outer = static_cast<float>(ring) * ringWidth;
            const auto saturation = (outer - ringWidth / 2.0f) / radius;
            const auto middle = outer - cap;
            const auto count = middle > 0.0f
                                   ? std::min(segments, static_cast<uint32>(TWO_PI * middle / (cap * MIN_ARC_RATIO)))
                                   : 0u;
            if (count < MIN_SEGMENTS) {
                auto color = widget.displayedColorAt(widget.getHue(), saturation);
                color.a -= transparency;
                renderer.setPenColor(color);
                renderer.drawCircle({center.x, center.y}, outer);
                break;
            }
            const auto step = TWO_PI / static_cast<float>(count);
            const auto shift = cap / middle;
            for (auto segment = 0u; segment < count; ++segment) {
                const auto from = static_cast<float>(segment) * step;
                const auto to = from + step;
                auto color = widget.displayedColorAt((from + to) / 2.0f / TWO_PI, saturation);
                color.a -= transparency;
                renderer.setPenColor(color);
                renderer.drawLine(
                    {static_cast<float>(center.x) + middle * std::cos(from + shift) / aspectRatio,
                     static_cast<float>(center.y) + middle * std::sin(from + shift)},
                    {static_cast<float>(center.x) + middle * std::cos(to + shift) / aspectRatio,
                     static_cast<float>(center.y) + middle * std::sin(to + shift)},
                    width);
            }
        }
        const auto angle = widget.getHue() * TWO_PI;
        const auto distance = radius * widget.getSaturation();
        auto wheelCursor = resources.customColor ? resources.color : shadowDark;
        wheelCursor.a -= transparency;
        renderer.setPenColor(wheelCursor);
        renderer.drawCircle(
            {static_cast<float>(center.x) + distance * std::cos(angle) / aspectRatio,
             static_cast<float>(center.y) + distance * std::sin(angle)},
            widget.getCursorRadius(),
            widget.getCursorBorder());
    }

}
