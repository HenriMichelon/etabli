export module etabli.workbench;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.event_subscriptions;
import etabli.main_loop;
import etabli.native_window;
import etabli.tool_launcher;
import etabli.utils;
import etabli.workbench.events;
import etabli.workbench.tool_catalog;
import etabli.workbench.window;

export namespace etabli::workbench {
    class Workbench {
    public:
        Workbench(const NativeWindowConfiguration &configuration) : window{configuration} {
            subscriptions.subscribe(LAUNCH_TOOL, [](const auto &event) { launch(event.payload); });
            subscriptions.subscribe(QUIT, [this](const auto &) { mainLoop.requestQuit(); });
        }

        int run(const std::function<bool()> &isInterrupted) {
            return mainLoop.run(window.getNativeWindow(), isInterrupted);
        }

    private:
        MainLoop mainLoop;
        WorkbenchWindow window;
        EventSubscriptions subscriptions;

        static void launch(const std::string &id) {
            const auto entry = std::ranges::find_if(DESKTOP_ENTRIES, [&id](const DesktopEntry &item) {
                return item.kind == DesktopEntryKind::TOOL && item.id == id;
            });
            if (entry == DESKTOP_ENTRIES.end()) {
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
