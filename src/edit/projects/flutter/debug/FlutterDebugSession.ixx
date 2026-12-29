export module etabli.edit.projects.flutter.debug.session;

import std;
import etabli.edit.launch_profile;
import etabli.edit.sources.dap_debug_session;
import etabli.edit.sources.debug_actions;
import etabli.edit.sources.debug_session;
import etabli.json;
import etabli.process_runner;

export namespace etabli::edit {
    class FlutterDebugSession final : public DapDebugSession {
    public:
        FlutterDebugSession(
            std::filesystem::path directory,
            LaunchProfile profile,
            std::function<void()> onClosed);
        ~FlutterDebugSession() override;

        void launch(const std::vector<Breakpoint> &locations) override;

    private:
        std::filesystem::path directory;
        LaunchProfile profile;
        std::function<void()> onClosed;
        std::mutex processMutex;
        std::string received;
        std::string diagnostics;
        std::optional<int> exitCode;
        bool receiveOverflow{};
        std::unique_ptr<ProcessRunner> process;

        void pollTransport() override;
        bool writePacket(std::string_view packet) override;
        void closeTransport() override;
        void configureLaunch(JsonValue args) const override;
    };
}
