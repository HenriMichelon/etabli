export module etabli.app.session_actions;

import std;

export namespace etabli {
    enum class SessionAction { LOGOUT, RESTART, POWER_OFF, SUSPEND, HIBERNATE, HYBRID_SLEEP, SWITCH_USER };

    constexpr bool endsSession(SessionAction action) {
        return action == SessionAction::LOGOUT || action == SessionAction::RESTART ||
               action == SessionAction::POWER_OFF;
    }

    std::vector<SessionAction> getAvailableSessionActions();
    std::string getSessionUserName();
    std::optional<std::string> performSessionAction(SessionAction action);
}
