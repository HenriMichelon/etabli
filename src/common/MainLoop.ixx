export module etabli.main_loop;

export import etabli.event_manager;
export import etabli.signal_manager;
export import etabli.window_event;
import std;
import etabli.context;
import etabli.native_window;

export namespace etabli {
    class MainLoop {
    public:
        inline static const Signal<NativeWindow *> BEFORE_WINDOW_CLOSE;
        inline static const Signal<> QUIT;
        inline static const Signal<> PROCESS;

        EventManager &events = ctx().events;
        SignalManager &signals = ctx().signals;

        int run(
            NativeWindow &window,
            const std::function<bool()> &isInterrupted = {});
        int run(
            std::span<NativeWindow *const> windows,
            const std::function<bool()> &isInterrupted = {});
        void requestQuit() { quitRequested = true; }

    private:
        bool quitRequested = false;

        bool dispatch(
            NativeWindow &window,
            const NativeWindowEvent &event);
    };
}
