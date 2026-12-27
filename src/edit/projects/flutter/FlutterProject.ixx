export module etabli.edit.flutter_project;

import std;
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
        void setProjectActive(bool selected);
        std::shared_ptr<ui::Widget> createToolbar(
            Context &context,
            const Theme &theme) const;

    private:
        UniqueResource eventTarget;
        std::filesystem::path directory;
        FlutterHelper flutter;
        BottomPanel *bottomPanel{};
        std::shared_ptr<LogPanel> logs;
        std::shared_ptr<DebugPanel> debugger;
        std::string logsLabel;
        bool active{};
        bool debugging{};
        std::vector<FlutterDevice> devices;
        std::string selectedDevice;
        std::string runningDevice;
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
        void launch(const std::string &device);
        void debug(const std::string &device);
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
