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

export module etabli.edit.undo_manager;

import std;
import etabli.context;
import etabli.edit.events;

export namespace etabli::edit {
    class UndoManager {
    public:
        UndoManager(unique_id windowId) {
            subscriptions.subscribe(UNDO, [this, windowId](const auto &event) {
                if (event.windowId == windowId && action) {
                    const auto undo = action;
                    undo();
                }
            });
            subscriptions.subscribe(UNDO_TARGET_CHANGED, [this, windowId](const auto &event) {
                if (event.payload.windowId == windowId) {
                    const auto wasAvailable = static_cast<bool>(action);
                    action = event.payload.action;
                    const auto available = static_cast<bool>(action);
                    if (available != wasAvailable) {
                        ctx().events.pushFrom(windowId, UNDO_AVAILABILITY_CHANGED, available);
                    }
                }
            });
        }

    private:
        std::function<void()> action;
        EventSubscriptions subscriptions;
    };
}
