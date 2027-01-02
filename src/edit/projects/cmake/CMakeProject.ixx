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

export module etabli.edit.cmake_project;

import std;
import etabli.edit.launch_profile;
import etabli.edit.launch_profiles;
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

        void bindLaunchProfiles(const std::shared_ptr<LaunchProfiles> &profiles);
        LaunchProfileOptions getLaunchProfileOptions() const;

        void setProjectActive(bool active);

        std::shared_ptr<ui::Widget> createToolbar(
            Context &context,
            const Theme &theme);

    private:
        enum class Operation { IDLE, CONFIGURE, BUILD, CLEAN, RUN };

        UniqueResource eventTarget;
        std::shared_ptr<LaunchProfiles> launchProfiles;
        std::filesystem::path directory;
        std::filesystem::path cmakeListsPath;
        std::shared_ptr<ProjectPreferences> preferences;
        CMakeHelper cmake;
        std::optional<CMakeToolchain> pendingToolchain;
        std::list<std::string> targets;
        std::string target;
        std::map<std::string, std::optional<std::filesystem::path>> targetExecutables;
        std::string buildingTarget;
        std::optional<LaunchProfile> pendingLaunch;
        bool pendingDebug{};
        Operation operation{Operation::IDLE};
        bool stopRequested{};
        bool cleanConfirmationPending{};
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
        bool canClean() const;
        void confirmClean();
        void clean(const std::string &buildType);
        void run();
        void debug();
        void launchSelected(bool debug);
        void launch(
            const LaunchProfile &profile,
            bool debug);
        void buildTarget(const std::string &name);
        void stop();
        void selectTarget(const std::string &name);
        void selectDebugger(const std::string &name);
        std::string getDebuggerName() const;
        void selectBuildType(const std::string &buildType);
        void setBuildType(const std::string &buildType);
        void publishState() const;
        std::optional<std::filesystem::path> executable(const std::string &name) const;
        bool resolveExecutable(const std::string &name);
        std::function<void(bool)> completion();
        void complete(bool success);
        void fail(const std::exception &error);
    };
}
