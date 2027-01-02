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

export module etabli.edit.flutter_project;

import std;
import etabli.edit.launch_profile;
import etabli.edit.launch_profiles;
import etabli.edit.context;
import etabli.edit.project_preferences;
import etabli.edit.projects.flutter.actions;
import etabli.edit.projects.flutter.helper;
import etabli.edit.sources.debug_panel;
import etabli.edit.ui.panel.bottom;
import etabli.edit.ui.panel.log;
import etabli.edit.ui.theme;
import etabli.event_subscriptions;
import etabli.json;
import etabli.log;
import etabli.process_runner;
import etabli.resources.unique;
import etabli.timer;
import etabli.ui.core;

export namespace etabli::edit {
    class FlutterProject {
    public:
        FlutterProject(std::filesystem::path directory);
        ~FlutterProject();

        const std::filesystem::path &getDirectory() const { return directory; }
        std::string getTypeLabel() const { return "Flutter"; }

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
        FlutterHelper flutter;
        BottomPanel *bottomPanel{};
        std::shared_ptr<LogPanel> logs;
        std::shared_ptr<DebugPanel> debugger;
        bool active{};
        bool debugging{};
        std::vector<FlutterDevice> devices;
        std::string selectedDevice;
        std::optional<LaunchProfile> runningProfile;
        std::string appId;
        bool started{};
        bool stopping{};
        bool restartPending{};
        int nextRequestId{};
        std::optional<int> hotRestartRequest;
        std::shared_ptr<Timer> stopTimer;
        EventSubscriptions subscriptions;
        std::unique_ptr<ProcessRunner> discovery;
        std::unique_ptr<ProcessRunner> session;
        std::unique_ptr<ProcessRunner> buildProcess;

        void publishState() const;
        void dispatch(const FlutterCommand &command);
        void refresh();
        void launchSelected(
            const std::string &device,
            bool debug);
        void launch(const LaunchProfile &profile);
        void debug(const LaunchProfile &profile);
        void build(const FlutterDevice &device);
        void stop(bool restart);
        void hotRestart();
        void complete(int code);
        void receiveOutput(const FlutterOutput &output);
        void receiveMessage(const JsonValue &message);
        void append(
            LogLevel level,
            const std::string &line) const;
    };
}
