export module etabli.edit.golang_project;

import std;
import etabli.directory_watcher;
import etabli.edit.context;
import etabli.edit.project_preferences;
import etabli.edit.projects.golang.helper;
import etabli.edit.projects.golang.output_panel;
import etabli.edit.sources.debug_panel;
import etabli.edit.ui.panel.bottom;
import etabli.edit.ui.theme;
import etabli.event_subscriptions;
import etabli.process_runner;
import etabli.resources.unique;
import etabli.timer;
import etabli.ui.core;

export namespace etabli::edit {
    struct GoExecution {
        std::unique_ptr<ProcessRunner> process;
        bool stopping{};
    };

    class GoProject {
    public:
        GoProject(std::filesystem::path directory);
        ~GoProject();

        const std::filesystem::path &getDirectory() const { return directory; }
        bool supportsRest() const { return true; }
        std::string getTypeLabel() const { return "Golang"; }

        void attachBottomTabs(
            BottomPanel &panel,
            Context &context,
            const Theme &theme,
            ProjectPreferences &preferences,
            const std::string &label);
        void setProjectActive(bool selected);
        std::shared_ptr<ui::Widget> createToolbar(
            Context &context,
            const Theme &theme) const;

    private:
        UniqueResource eventTarget;
        std::filesystem::path directory;
        GoHelper go;
        BottomPanel *bottomPanel{};
        ProjectPreferences *preferences{};
        std::shared_ptr<GoOutputPanel> output;
        std::shared_ptr<DebugPanel> debugger;
        bool active{};
        bool reloadEnabled{};
        std::string selectedCommand;
        std::string pendingRestart;
        std::unique_ptr<DirectoryWatcher> watcher;
        std::shared_ptr<Timer> watchTimer;
        std::vector<std::string> commands;
        EventSubscriptions subscriptions;
        std::map<std::string, GoExecution> executions;

        void publishState() const;
        void refreshCommands();
        void pollChanges();
        void selectCommand(const std::string &name);
        void run(
            const std::string &name,
            bool revealOutput);
        void stop(const std::string &name);
    };
}
