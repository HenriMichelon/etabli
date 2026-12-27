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
