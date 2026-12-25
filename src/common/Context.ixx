export module etabli.context;

import std;

export import etabli.deferred_actions;
export import etabli.event_manager;
export import etabli.event_subscriptions;
export import etabli.signal_manager;
export import etabli.resources.image_manager;
export import etabli.timers;
export import etabli.types;

export namespace etabli {
    class Context {
    public:
        std::string clipboardText;
        EventManager events;
        SignalManager signals;
        DeferredActions defer;
        Timers timers;
        ImageManager images;

        void process() {
            timers.process();
            events.process();
            defer.process();
        }
    };

    inline Context &ctx() {
        static Context context;
        return context;
    }
}
