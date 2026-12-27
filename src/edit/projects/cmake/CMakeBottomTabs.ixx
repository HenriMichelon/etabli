export module etabli.edit.projects.cmake.bottom_tabs;

import std;
import etabli.edit.context;
import etabli.edit.project_preferences;
import etabli.edit.sources.debug_panel;
import etabli.edit.ui.panel.bottom;
import etabli.edit.ui.panel.log;
import etabli.edit.ui.theme;
import etabli.event_handler_manager;
import etabli.event_subscriptions;

export namespace etabli::edit {
    class CMakeBottomTabs {
    public:
        CMakeBottomTabs(
            BottomPanel &panel,
            Context &context,
            const Theme &theme,
            const std::filesystem::path &directory,
            ProjectPreferences &preferences,
            EventId projectId,
            const std::string &label);

        void setProjectActive(bool active);

    private:
        BottomPanel &panel;
        std::shared_ptr<LogPanel> output;
        std::shared_ptr<DebugPanel> debugger;
        EventSubscriptions subscriptions;
    };
}
