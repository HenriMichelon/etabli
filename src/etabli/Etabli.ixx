export module etabli.app;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.event_subscriptions;
import etabli.main_loop;
import etabli.native_window;
import etabli.tool_launcher;
import etabli.utils;
import etabli.app.events;
import etabli.app.theme;
import etabli.app.tool_catalog;
import etabli.app.window;

export namespace etabli {
    class Etabli {
    public:
        Etabli(
            const NativeWindowConfiguration &configuration,
            const theme::Theme &appearance)
            : catalog{getResourceDirectory() / "etabli" / "catalog.json"},
              window{
                  configuration,
                  catalog,
                  appearance} {
            subscriptions.subscribe(LAUNCH_TOOL, [this](const auto &event) { launch(event.payload); });
            subscriptions.subscribe(QUIT, [this](const auto &) { mainLoop.requestQuit(); });
        }

        int run(const std::function<bool()> &isInterrupted) {
            return mainLoop.run(window.getNativeWindow(), isInterrupted);
        }

    private:
        const ToolCatalog catalog;
        MainLoop mainLoop;
        EtabliWindow window;
        EventSubscriptions subscriptions;

        void launch(const std::string &id) {
            const auto *entry = catalog.find(DesktopEntryKind::TOOL, id);
            if (!entry) {
                ctx().events.push(TOOL_LAUNCH_FAILED, {id, {}});
                return;
            }

            try {
                auto executable = getResourceDirectory() / "bin" / entry->executable;
#ifdef _WIN32
                executable += ".exe";
#endif
                launchTool(executable);
            } catch (const std::exception &error) {
                ctx().events.push(TOOL_LAUNCH_FAILED, {entry->label, error.what()});
                return;
            }
            ctx().events.push(TOOL_LAUNCHED);
        }
    };
}
