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

export module etabli.edit.golang_project;

import std;
import etabli.edit.launch_output_directory;
import etabli.edit.launch_profile;
import etabli.edit.launch_profiles;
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
import etabli.types;
import etabli.ui.core;

export namespace etabli::edit {
    struct GoExecution {
        LaunchProfile profile;
        std::unique_ptr<LaunchOutputDirectory> artifactDirectory;
        std::unique_ptr<ProcessRunner> process;
        bool stopping{};
    };

    class GoProject {
    public:
        GoProject(
            std::filesystem::path directory,
            std::filesystem::path workspace = {});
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
        void bindLaunchProfiles(const std::shared_ptr<LaunchProfiles> &profiles);
        LaunchProfileOptions getLaunchProfileOptions() const;

        void setProjectActive(bool selected);
        std::shared_ptr<ui::Widget> createToolbar(
            Context &context,
            const Theme &theme) const;

    private:
        UniqueResource eventTarget;
        std::shared_ptr<LaunchProfiles> launchProfiles;
        std::filesystem::path directory;
        std::filesystem::path workspace;
        GoHelper go;
        BottomPanel *bottomPanel{};
        unique_id windowId{};
        ProjectPreferences *preferences{};
        std::shared_ptr<GoOutputPanel> output;
        std::shared_ptr<DebugPanel> debugger;
        bool active{};
        std::optional<LaunchProfile> reloadProfile;
        std::string selectedCommand;
        std::string pendingRestart;
        std::unique_ptr<DirectoryWatcher> watcher;
        std::shared_ptr<Timer> watchTimer;
        std::vector<std::string> commands;
        EventSubscriptions subscriptions;
        std::map<std::string, GoExecution> executions;
        std::unique_ptr<ProcessRunner> discovery;
        std::filesystem::file_time_type workspaceStamp{std::filesystem::file_time_type::min()};
        std::filesystem::file_time_type workspaceSumStamp{std::filesystem::file_time_type::min()};
        bool discovered{};
        bool discoveryFailed{};
        bool refreshPending{};
        std::string reloadAfterDiscovery;

        std::optional<LaunchProfile> getActiveFileProfile() const;
        void publishState() const;
        void refreshCommands();
        void completeDiscovery(const GoDiscovery &result);
        void reloadCommand(const LaunchProfile &profile);
        void launchSelected(
            const std::string &name,
            bool debug);
        void startExecution(
            GoExecution &execution,
            bool build);
        void pollChanges();
        void selectCommand(const std::string &name);
        void run(
            const LaunchProfile &profile,
            bool revealOutput,
            bool activeFile = false);
        void stop(const std::string &name);
    };
}
