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

module etabli.ui.window_title_bar;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.icon_svg;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.window_decoration_metrics;
import etabli.window_event;

namespace etabli::ui {
    constinit const Event<bool> WindowTitleBar::OnCloseRequested{};

    WindowTitleBar::WindowTitleBar(
        std::string title,
        WindowTitleBarStyle style)
        : title{std::move(title)},
          style{std::move(style)} {}

    void WindowTitleBar::onAttach() {
        skipInvisibleChildren(true);
        const auto controlAlignment = style.controlsUsePixels ? Alignment::NONE : Alignment::LEFTCENTER;
        const auto button = create<Button>(style.closeButtonResource, controlAlignment);
        closeButton = button;
        closeButton->setTabStop(false);
        sizeControl(button->create<IconSVG>(style.closeIconResource, Alignment::CENTER, style.closeIcon));
        if (style.controlsUsePixels) {
            buttonPixels = std::max(1, static_cast<int>(std::lround(button->getRequestedHeight())));
            captionArea = create<Panel>(Alignment::NONE);
            captionArea->setDrawBackground(false);
            caption = captionArea->create<Text>(Alignment::LEFTCENTER, title);
            layoutControls();
        } else {
            setPadding(style.padding);
            caption = create<Text>(Alignment::LEFTCENTER, title);
        }
        subscribe(UIEvent::OnClick, closeButton->id, [this](const auto &) {
            ctx().events.push(OnCloseRequested, false, id);
        });
        subscribe(UIEvent::OnKeyDown, closeButton->id, [this](const auto &event) {
            if (event.payload.key == KeyCode::enter) {
                ctx().events.push(OnCloseRequested, true, id);
            }
        });
    }

    void WindowTitleBar::onDetach() {
        actions.clear();
        controls.clear();
        closeButton.reset();
        captionArea.reset();
        caption.reset();
    }

    void WindowTitleBar::onResize() { layoutControls(); }

    void WindowTitleBar::eventAspectRatioChanged() {
        for (const auto &[weak, pixels] : controls) {
            if (const auto control = weak.lock()) {
                updateControlSize(*control, pixels);
            }
        }
        Box::eventAspectRatioChanged();
        layoutControls();
    }

    void WindowTitleBar::setTitle(const std::string &text) {
        title = text;
        if (caption) {
            caption->setText(title);
        }
    }

    void WindowTitleBar::setTitleColor(const Color &color) {
        if (caption) {
            caption->setTextColor(color);
        }
    }

    void WindowTitleBar::addAction(
        const std::shared_ptr<Widget> &action,
        const std::string &resource) {
        if (style.controlsUsePixels) {
            addAfter(action, nullptr, Alignment::NONE, resource);
            actions.push_back(action);
            layoutControls();
        } else {
            addAfter(action, nullptr, Alignment::RIGHTCENTER, resource);
        }
    }

    void WindowTitleBar::layoutControls() {
        if (!captionArea) {
            return;
        }
        const auto pixel = getRenderer().getPixelSize();
        if (pixel.x <= 0.0f || pixel.y <= 0.0f) {
            return;
        }
        const auto &bar = getRect();
        const auto width = static_cast<int>(std::lround(bar.width / pixel.x));
        const auto height = static_cast<int>(std::lround(bar.height / pixel.y));
        if (width <= 0 || height <= 0) {
            return;
        }
        const WindowDecorationMetrics<int> metrics{
            .titleButtonSize = buttonPixels,
            .padding = static_cast<int>(std::lround(style.padding)),
        };
        const auto count = static_cast<int>(actions.size());
        const auto extent = metrics.titleButtonExtent(width, count);
        const auto bottom = height - metrics.titleButtonTop(height, extent) - extent;
        const auto place = [&bar, &pixel](Widget &control, int x, int y, int w, int h) {
            control.setPos(bar.x + x * pixel.x, bar.y + y * pixel.y);
            const auto width = w * pixel.x;
            const auto height = h * pixel.y;
            if (control.getRequestedWidth() != width || control.getRequestedHeight() != height) {
                control.setSize(width, height);
            }
        };
        place(*closeButton, metrics.titleMargin(), bottom, extent, extent);
        for (auto index = 0; index < count; ++index) {
            const auto fromRight = count - index;
            place(*actions[index], metrics.rightTitleButtonX(width, fromRight, extent), bottom, extent, extent);
        }
        place(*captionArea, metrics.titleTextX(extent), 0, metrics.titleTextWidth(width, count, extent), height);
    }

    void WindowTitleBar::sizeControl(const std::shared_ptr<Widget> &control) {
        if (style.controlsUsePixels) {
            const auto pixels = control->getRequestedHeight();
            controls.emplace_back(control, pixels);
            updateControlSize(*control, pixels);
        }
    }

    void WindowTitleBar::updateControlSize(
        Widget &control,
        float pixels) const {
        const auto pixel = getRenderer().getPixelSize();
        const auto width = static_cast<float>(pixels * pixel.x);
        const auto height = static_cast<float>(pixels * pixel.y);
        if (width > 0.0f && height > 0.0f &&
            (control.getRequestedWidth() != width || control.getRequestedHeight() != height)) {
            control.setSize(width, height);
        }
    }
}
