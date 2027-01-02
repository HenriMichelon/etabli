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

export module etabli.context;

import std;
import vireo;
import etabli.log;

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
        LoggingConfiguration loggingConfiguration{};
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
        ImageManager images;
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
            if constexpr (Log::isLoggingEnabled()) {
                Log::init(configuration.loggingConfiguration);
            }
            active = this;
        }

        ~Context() {
            asyncTasks._waitAll();
            if constexpr (Log::isLoggingEnabled()) {
                Log::shutdown();
            }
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
