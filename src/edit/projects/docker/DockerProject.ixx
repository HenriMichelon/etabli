export module etabli.edit.docker_project;

import std;
import etabli.edit.context;
import etabli.edit.projects.docker.actions;
import etabli.edit.projects.docker.helper;
import etabli.edit.projects.docker.logs_panel;
import etabli.edit.ui.panel.bottom;
import etabli.edit.ui.theme;
import etabli.event_subscriptions;
import etabli.process_runner;
import etabli.resources.unique;
import etabli.types;
import etabli.ui.core;

export namespace etabli::edit {
    class DockerProject {
    public:
        DockerProject(std::filesystem::path directory);

        const std::filesystem::path &getDirectory() const { return directory; }
        std::string getTypeLabel() const { return "Docker"; }

        void attachBottomTabs(
            BottomPanel &panel,
            Context &context,
            const Theme &theme,
            const std::string &label);
        void setProjectActive(bool active);
        std::shared_ptr<ui::Widget> createToolbar(
            Context &context,
            const Theme &theme) const;

    private:
        UniqueResource eventTarget;
        std::filesystem::path directory;
        DockerHelper docker;
        BottomPanel *bottomPanel{};
        std::shared_ptr<DockerLogsPanel> logsPanel;
        std::string logsLabel;
        unique_id windowId{};
        bool active{};
        std::size_t logGeneration{};
        std::vector<std::string> services;
        EventSubscriptions subscriptions;
        std::unique_ptr<ProcessRunner> readProcess;
        std::unique_ptr<ProcessRunner> commandProcess;
        std::vector<std::unique_ptr<ProcessRunner>> logProcesses;

        void readServices();
        void publishState() const;
        void run(DockerCommand command);
        void followLogs();
        void reportError(const std::string &message) const;
    };
}
