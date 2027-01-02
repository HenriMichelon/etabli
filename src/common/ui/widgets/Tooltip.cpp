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

module etabli.ui.tooltip;

import std;
import etabli.context;
import etabli.event_handler_manager;
import etabli.event_manager;
import etabli.event_subscriptions;
import etabli.geometry_2d;
import etabli.native_window;
import etabli.renderers.vector_2d;
import etabli.timers;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.text;
import etabli.window_event;

namespace etabli::ui {

    Tooltip::Tooltip(
        const std::string &text,
        const float x,
        const float y)
        : Popup{
              x,
              y},
          text{text} {
        drawBackground = false;
    }

    void Tooltip::setResources(
        const std::string &resBox,
        const std::string &resText) {
        removeAll();
        textResource = resText;
        box = add(std::make_shared<Box>(), Alignment::FILL, resBox, true);
        content = create<Widget>(Alignment::FILL);
        content->setDrawBackground(false);
        content->setHBorder(textPadding);
        content->setVBorder(textPadding);
        rebuild();
    }

    void Tooltip::setText(const std::string &text) {
        this->text = text;
        if (content != nullptr) {
            rebuild();
        }
    }

    void Tooltip::setTextPadding(const float padding) {
        textPadding = padding;
        if (content == nullptr) {
            return;
        }
        content->setHBorder(textPadding);
        content->setVBorder(textPadding);
        rebuild();
    }

    void Tooltip::onAttach() {
        if (content == nullptr) {
            setResources();
        }
        rebuild();
        Popup::onAttach();
    }

    void Tooltip::rebuild() {
        content->removeAll();
        auto width = 0.0f;
        auto height = 0.0f;
        for (std::size_t start = 0; start <= text.size();) {
            const auto end = text.find('\n', start);
            const auto &line = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
            const auto &item = content->create<Text>(textResource, Alignment::TOP, line);
            width = std::max(width, item->getRequestedWidth());
            height += item->getRequestedHeight() + 1.0f;
            if (end == std::string::npos) {
                break;
            }
            start = end + 1;
        }
        hangFromAnchor(width + textPadding * 2.0f, std::max(0.0f, height - 1.0f) + textPadding * 2.0f);
        refresh();
    }

    TooltipManager::TooltipManager(NativeWindow &nativeWindow) {
        screen = nativeWindow.createUiWindow(RECT_FULLSCREEN);
    }

    TooltipManager::~TooltipManager() {
        if (timerShow) {
            timerShow->stop();
        }
    }

    void TooltipManager::hideCurrent() {
        if (timerShow) {
            timerShow->stop();
            timerShow.reset();
        }
        hovered = 0;
        if (auto tooltip = std::exchange(current, {})) {
            if (transient && tooltip->getParent()) {
                tooltip->getParent()->remove(tooltip);
            } else {
                tooltip->setVisible(false);
            }
        }
        transient = false;
    }

    std::shared_ptr<Tooltip> TooltipManager::add(
        Window &host,
        const std::string &text) {
        auto tooltip = host.add(std::make_shared<Tooltip>(text), Alignment::NONE, {}, true);
        tooltip->setResources(defaultBoxRes, defaultTextRes);
        tooltip->setVisible(false);
        return tooltip;
    }

    TooltipManager::HoverRegistration TooltipManager::watch(
        const std::shared_ptr<Widget> &target,
        const std::string &text,
        const bool below,
        const bool anchorToPointer) {
        return watch(target, [this, text](Window &host) { return add(host, text); }, below, true, anchorToPointer);
    }

    TooltipManager::HoverRegistration TooltipManager::watch(
        const std::shared_ptr<Widget> &target,
        std::function<std::shared_ptr<Tooltip>(Window &)> create,
        const bool below,
        const bool transient,
        const bool anchorToPointer) {
        auto &owner = target->getWindow();
        const auto nativeId = target->getNativeWindow().id;
        const bool fullscreen = static_cast<bool>(screen);
        const auto id = ++nextRegistration;
        const auto hide = [this, id](const auto &) {
            if (hovered == id) {
                hideCurrent();
            }
        };
        return {
            id,
            {
                events.subscribe(
                    UIEvent::OnMouseMove,
                    fullscreen ? nativeId : owner.id,
                    [this,
                     target = std::weak_ptr{target},
                     create = std::move(create),
                     below,
                     fullscreen,
                     transient,
                     anchorToPointer,
                     id,
                     hide](const EventMessage<UIEventMouseMove> &event) {
                        const auto widget = target.lock();
                        if (!widget || !widget->isAttached() || !widget->isVisible() || event.payload.buttonsState) {
                            hide(event);
                            return;
                        }
                        const auto rect = fullscreen ? widget->getScreenRect() : widget->getRect();
                        const Point2D pointer{event.payload.x, event.payload.y};
                        if (!rect.contains(pointer.x, pointer.y)) {
                            hide(event);
                            return;
                        }
                        pointerPosition = pointer;
                        if (hovered == id) {
                            return;
                        }
                        hideCurrent();
                        hovered = id;
                        this->transient = transient;
                        timerShow = ctx().timers.create(
                            TIME_BEFORE_SHOW,
                            [this, target, create, below, fullscreen, anchorToPointer, id] {
                                const auto widget = target.lock();
                                if (hovered != id || !widget || !widget->isAttached() || !widget->isVisible()) {
                                    return;
                                }
                                const auto rect = fullscreen ? widget->getScreenRect() : widget->getRect();
                                const auto pointer = pointerPosition;
                                if (!rect.contains(pointer.x, pointer.y)) {
                                    return;
                                }
                                auto tooltip = create(screen ? *screen : widget->getWindow());
                                if (!tooltip->isAttached()) {
                                    return;
                                }
                                current = tooltip;
                                tooltip->setVisible(true);
                                const auto &area = tooltip->getParent()->getRect();
                                const auto width = tooltip->getWidth();
                                const auto height = tooltip->getHeight();
                                const auto x = std::clamp(
                                    anchorToPointer ? pointer.x : rect.x,
                                    area.x,
                                    area.x + std::max(0.0f, area.width - width));
                                const auto clearance = anchorToPointer
                                                           ? POINTER_CLEARANCE_PIXELS *
                                                                 tooltip->getRenderer().getCanvasHeight() /
                                                                 std::max(
                                                                     1,
                                                                     tooltip->getNativeWindow().getClientSize().height)
                                                           : 0.0f;
                                const auto lower = (anchorToPointer ? pointer.y - clearance : rect.y) - height;
                                const auto upper = anchorToPointer ? pointer.y + clearance : rect.y + rect.height;
                                const auto limit = area.y + std::max(0.0f, area.height - height);
                                const auto y = below ? (lower >= area.y ? lower : upper)
                                                     : (upper <= limit ? upper : lower);
                                tooltip->setPos(x, std::clamp(y, area.y, limit));
                            });
                    }),
                events.subscribe(UIEvent::OnMouseLeave, owner.id, hide),
                events.subscribe(UIEvent::OnHide, owner.id, hide),
                events.subscribe(UIEvent::OnMouseDown, nativeId, hide),
            },
        };
    }

    void TooltipManager::unwatch(const HoverRegistration &registration) {
        for (const auto subscription : registration.subscriptions) {
            events.unsubscribe(subscription);
        }
        if (hovered == registration.id) {
            hideCurrent();
        }
    }

    std::shared_ptr<Tooltip> TooltipManager::add(
        const std::shared_ptr<Widget> &parent,
        const std::string &text,
        const bool below) {
        auto tooltip = add(screen ? *screen : parent->getWindow(), text);
        tooltip->setUserData(watch(parent, [tooltip](Window &) { return tooltip; }, below, false, false));
        return tooltip;
    }

    std::shared_ptr<Tooltip> TooltipManager::add(
        const std::shared_ptr<Widget> &parent,
        TextProvider provider,
        const bool below) {
        auto tooltip = add(parent, provider(), below);
        tooltip->subscribe(UIEvent::OnShow, tooltip->id, [tooltip, provider](const EventMessage<void> &) {
            const auto rect = tooltip->getRect();
            tooltip->setText(provider());
            tooltip->setPos(rect.x, rect.y);
        });
        return tooltip;
    }

    void TooltipManager::remove(const std::shared_ptr<Tooltip> &tooltip) {
        unwatch(std::any_cast<HoverRegistration>(tooltip->getUserData()));
        if (auto *parent = tooltip->getParent()) {
            parent->remove(tooltip);
        }
    }

    void TooltipManager::setResources(
        const std::string &resBox,
        const std::string &resText) {
        defaultBoxRes = resBox;
        defaultTextRes = resText;
    }

}
