export module etabli.edit.golang_project;

import std;
import etabli.edit.context;
import etabli.edit.projects.golang.helper;
import etabli.edit.projects.golang.output_panel;
import etabli.edit.ui.panel.bottom;
import etabli.edit.ui.theme;
import etabli.event_subscriptions;
import etabli.process_runner;
import etabli.resources.unique;
import etabli.ui.core;

export namespace etabli::edit {
    struct GoExecution {
        std::unique_ptr<ProcessRunner> process;
        bool stopping{};
    };

    class GoProject {
    public:
        GoProject(std::filesystem::path directory);

        const std::filesystem::path &getDirectory() const { return directory; }
        std::string getTypeLabel() const { return "Golang"; }

        void attachBottomTabs(
            BottomPanel &panel,
            Context &context,
            const Theme &theme,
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
        std::shared_ptr<GoOutputPanel> output;
        std::string outputLabel;
        bool active{};
        std::vector<std::string> commands;
        EventSubscriptions subscriptions;
        std::map<std::string, GoExecution> executions;

        void publishState() const;
        void run(const std::string &name);
        void stop(const std::string &name);
    };
}
