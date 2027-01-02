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

export module etabli.ui.check_widget;

import etabli.context;
import etabli.window_event;
import etabli.ui.core;

export namespace etabli::ui {

    /**
     * Base class for all two-states widgets.
     */
    class CheckWidget : public Widget {
    public:
        /**
         * State of the widget.
         */
        enum State {
            UNCHECK = 0,
            CHECK = 1,
        };

        /**
         * Returns the current state of the widget.
         */
        auto getState() const { return state; }

        /**
         * Changes the state of the widget.
         */
        virtual void setState(State newState);

        bool eventMouseDown(
            MouseButton button,
            float x,
            float y) override;

    protected:
        CheckWidget(Type type);

    private:
        State state{UNCHECK};
    };
}
