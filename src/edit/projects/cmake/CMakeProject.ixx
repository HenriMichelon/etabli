export module etabli.edit.cmake_project;

import std;
import etabli.edit.context;
import etabli.edit.project;
import etabli.edit.projects.cmake.bottom_tabs;
import etabli.edit.ui.panel.bottom;
import etabli.edit.projects.cmake.helper;
import etabli.edit.projects.cmake.toolbar;
import etabli.edit.ui.theme;
import etabli.event_subscriptions;
import etabli.process_runner;
import etabli.types;
import etabli.ui.core;

export namespace etabli::edit {
    class CMakeProject : public Project, public std::enable_shared_from_this<CMakeProject> {
    public:
        static std::shared_ptr<Project> detect(const std::filesystem::path &directory);
        ~CMakeProject() override;

        const std::filesystem::path &getCMakeListsPath() const { return cmakeListsPath; }

        void attachBottomTabs(
            BottomPanel &panel,
            Context &context,
            const Theme &theme) override;

        std::shared_ptr<ui::Widget> createToolbar(
            Context &context,
            const Theme &theme) override;

    private:
        enum class Operation { IDLE, CONFIGURE, BUILD, RUN };

        std::filesystem::path cmakeListsPath;
        CMakeHelper cmake;
        std::list<std::string> targets;
        std::string target;
        std::map<std::string, std::optional<std::filesystem::path>> targetExecutables;
        Operation operation{Operation::IDLE};
        bool stopRequested{};
        bool breakpointKeyPressed{};
        unique_id windowId{};
        EventSubscriptions subscriptions;
        std::shared_ptr<CMakeToolBar> toolbar;
        std::unique_ptr<CMakeBottomTabs> bottomTabs;
        std::unique_ptr<ProcessRunner> runProcess;

        CMakeProject(
            const std::filesystem::path &directory,
            std::filesystem::path cmakeListsPath);
        void toggleBreakpointAtCaret() const;
        void configure();
        void build();
        void run();
        void debug() const;
        void stop();
        void selectTarget(const std::string &name);
        void publishState() const;
        std::optional<std::filesystem::path> executable() const;
        bool resolveExecutable(const std::string &name);
        std::function<void(bool)> completion();
        void complete(bool success);
        void fail(const std::exception &error);
    };
}
