export module etabli.edit.cmake_project;

import std;
import etabli.edit.context;
import etabli.edit.project_preferences;
import etabli.edit.projects.cmake.bottom_tabs;
import etabli.edit.ui.panel.bottom;
import etabli.edit.projects.cmake.helper;
import etabli.edit.projects.cmake.toolbar;
import etabli.edit.ui.theme;
import etabli.event_subscriptions;
import etabli.process_runner;
import etabli.resources.unique;
import etabli.types;
import etabli.ui.core;

export namespace etabli::edit {
    class CMakeProject : public std::enable_shared_from_this<CMakeProject> {
    public:
        static std::shared_ptr<CMakeProject> detect(
            const std::filesystem::path &directory,
            std::shared_ptr<ProjectPreferences> preferences);
        ~CMakeProject();

        std::string getTypeLabel() const { return "CMake"; }

        const auto &getDirectory() const { return directory; }
        const std::filesystem::path &getCMakeListsPath() const { return cmakeListsPath; }
        CMakeToolchain getToolchain() const;
        bool applyToolchain(const CMakeToolchain &toolchain);

        void attachBottomTabs(
            BottomPanel &panel,
            Context &context,
            const Theme &theme,
            const std::string &label);

        void setProjectActive(bool active);

        std::shared_ptr<ui::Widget> createToolbar(
            Context &context,
            const Theme &theme);

    private:
        enum class Operation { IDLE, CONFIGURE, BUILD, RUN };

        UniqueResource eventTarget;
        std::filesystem::path directory;
        std::filesystem::path cmakeListsPath;
        std::shared_ptr<ProjectPreferences> preferences;
        CMakeHelper cmake;
        std::optional<CMakeToolchain> pendingToolchain;
        std::list<std::string> targets;
        std::string target;
        std::map<std::string, std::optional<std::filesystem::path>> targetExecutables;
        Operation operation{Operation::IDLE};
        bool stopRequested{};
        unique_id windowId{};
        EventSubscriptions subscriptions;
        std::shared_ptr<CMakeToolBar> toolbar;
        std::unique_ptr<CMakeBottomTabs> bottomTabs;
        std::unique_ptr<ProcessRunner> runProcess;

        CMakeProject(
            const std::filesystem::path &directory,
            std::filesystem::path cmakeListsPath,
            std::shared_ptr<ProjectPreferences> preferences);
        ProcessRunner::LineCallback diagnosticOutput(bool configuring) const;
        void configure();
        void setToolchain(const CMakeToolchain &toolchain);
        void build();
        void run();
        void debug() const;
        void stop();
        void selectTarget(const std::string &name);
        void selectDebugger(const std::string &name);
        std::string getDebuggerName() const;
        void selectBuildType(const std::string &buildType);
        void setBuildType(const std::string &buildType);
        void publishState() const;
        std::optional<std::filesystem::path> executable() const;
        bool resolveExecutable(const std::string &name);
        std::function<void(bool)> completion();
        void complete(bool success);
        void fail(const std::exception &error);
    };
}
