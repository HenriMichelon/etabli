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

module;
#include <memory>
export module etabli.ui.tooltip;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.event_handler_manager;
import etabli.event_subscriptions;
import etabli.geometry_2d;
import etabli.timers;
import etabli.ui.box;
import etabli.ui.core;
import etabli.ui.popup;

export namespace etabli::ui {

    /**
     * %A Popup displaying a short help text in a Box
     */
    class Tooltip : public Popup {
    public:
        //! Default space between the borders of the tooltip & its text
        static constexpr float DEFAULT_TEXT_PADDING{4.0f};

        /**
         * Creates a tooltip.
         * @param text Text to display (can have multiple lines).
         * @param x X position of the anchor relative to the parent's origin.
         * @param y Y position of the ancho, relative to the parent's origin.
         */
        Tooltip(
            const std::string &text = "",
            float x = 0,
            float y = 0);

        /**
         * Returns the displayed text.
         */
        const auto &getText() const { return text; }

        /**
         * Changes the displayed text and resizes the tooltip.
         */
        void setText(const std::string &text);

        /**
         * Returns the space between the borders of the tooltip & its text.
         */
        auto getTextPadding() const { return textPadding; }

        /**
         * Changes the space between the borders of the tooltip and its text
         */
        void setTextPadding(float padding);

        /**
         * Sets the UI resources of the widgets created by the tooltip.
         * @param resBox Resource for the background box.
         * @param resText Resource for the lines of text.
         */
        void setResources(
            const std::string &resBox = "",
            const std::string &resText = "");

        void onAttach() override;

    private:
        std::string text;
        float textPadding{DEFAULT_TEXT_PADDING};
        std::string textResource;
        std::shared_ptr<Box> box;
        std::shared_ptr<Widget> content;

        void rebuild();
    };

    /**
        Fullscreen tooltips helper
     */
    class TooltipManager {
    public:
        static constexpr auto TIME_BEFORE_SHOW{1.0f};

        TooltipManager() = default;
        TooltipManager(NativeWindow &nativeWindow);

        ~TooltipManager();

        struct HoverRegistration {
            EventId id{};
            std::array<EventId, 4> subscriptions{};
        };

        HoverRegistration watch(
            const std::shared_ptr<Widget> &target,
            const std::string &text,
            bool below = false,
            bool anchorToPointer = false);
        void unwatch(const HoverRegistration &registration);

        using TextProvider = std::function<std::string()>;

        std::shared_ptr<Tooltip> add(
            const std::shared_ptr<Widget> &parent,
            const std::string &text = "",
            bool below = false);

        std::shared_ptr<Tooltip> add(
            const std::shared_ptr<Widget> &parent,
            TextProvider provider,
            bool below = false);

        void setResources(
            const std::string &resBox = "",
            const std::string &resText = "");

        void remove(const std::shared_ptr<Tooltip> &tooltip);

    private:
        static constexpr float POINTER_CLEARANCE_PIXELS{32.0f};

        std::shared_ptr<Window> screen;
        EventSubscriptions events;
        std::shared_ptr<Timer> timerShow;
        std::shared_ptr<Tooltip> current;
        std::string defaultBoxRes;
        std::string defaultTextRes;

        EventId nextRegistration{};
        EventId hovered{};
        Point2D pointerPosition{};
        bool transient{};

        HoverRegistration watch(
            const std::shared_ptr<Widget> &target,
            std::function<std::shared_ptr<Tooltip>(Window &)> create,
            bool below,
            bool transient,
            bool anchorToPointer);
        std::shared_ptr<Tooltip> add(
            Window &host,
            const std::string &text);
        void hideCurrent();
    };

}
