export module etabli.context;

import std;
import vireo;

export import etabli.async_tasks_pool;
export import etabli.deferred_actions;
export import etabli.event_manager;
export import etabli.event_subscriptions;
export import etabli.signal_manager;
export import etabli.resources.image_manager;
export import etabli.timers;
export import etabli.types;

export namespace etabli {
    struct ContextConfiguration {
        vireo::BackendConfiguration backendConfiguration{};
        std::size_t asyncTasksWorkersCount{std::max(1u, std::thread::hardware_concurrency())};
    };

    class Context;
    inline Context &ctx();

    class Context {
    private:
        friend Context &ctx();

        inline static Context *active = nullptr;
        vireo::BackendConfiguration backendConfiguration;
        std::shared_ptr<vireo::Vireo> device;
        vireo::PresentationSystem presentationSystem = vireo::PresentationSystem::DEFAULT;

    public:
        // Destroy callbacks and cached images before releasing the graphics device.
        ImageManager images;
        std::string clipboardText;
        EventManager events;
        SignalManager signals;
        DeferredActions defer;
        Timers timers;
        AsyncTasksPool asyncTasks;

        Context(const ContextConfiguration &configuration = {})
            : backendConfiguration{configuration.backendConfiguration},
              asyncTasks{std::max(
                  std::size_t{1},
                  configuration.asyncTasksWorkersCount)} {
            if (active) {
                throw std::logic_error("An Etabli context is already active");
            }
            active = this;
        }

        ~Context() {
            asyncTasks._waitAll();
            active = nullptr;
        }

        void process() {
            timers.process();
            events.process();
            defer.process();
        }

        const vireo::Vireo &getVireo(vireo::PresentationSystem system) {
            if (!device) {
                auto configuration = backendConfiguration;
                configuration.presentationSystem = system;
                auto graphics = vireo::Vireo::create(configuration);
                images.setDevice(*graphics);
                device = std::move(graphics);
                presentationSystem = system;
            } else if (system != presentationSystem) {
                throw std::logic_error("Etabli windows in the same context must share a presentation system");
            }
            return *device;
        }
    };

    inline Context &ctx() {
        if (!Context::active) {
            throw std::logic_error("An Etabli context must be active");
        }
        return *Context::active;
    }
}
