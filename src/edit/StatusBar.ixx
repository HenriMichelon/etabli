export module etabli.edit.status_bar;

import std;
import vireo;
import etabli.context;
import etabli.edit.style;
import etabli.edit.version;
import etabli.event_subscriptions;
import etabli.geometry_2d;
import etabli.native_window;
import etabli.renderers.vector_2d;
import etabli.ui.alignment;
import etabli.ui.box;
import etabli.ui.line;
import etabli.ui.text;
import etabli.utils;
import etabli.window_event;

export namespace etabli::edit {
    class StatusBar {
    public:
        StatusBar(NativeWindow &window) {
            const auto bar = window.createUiWindow(Rect{0.0f, 0.0f, VECTOR_2D_SCREEN_SIZE, 30.0f});
            bar->setWidget(std::make_shared<ui::Box>(), style::INSET_CONTAINER, style::COMPACT_PADDING);
            bar->setFontScale(bar->getFontScale() * style::SECONDARY_TEXT_SCALE);
            bar->create<ui::Text>(ui::Alignment::LEFTCENTER, GIT_VERSION)->setTextColor(style::SECONDARY_TEXT_COLOR);
            const auto separator = bar->create<ui::VLine>(
                "color=" + to_string(style::SEPARATOR_COLOR),
                ui::Alignment::LEFT);
            separator->setSize(style::SEPARATOR_WIDTH / bar->getAspectRatio(), 0.0f);
            bar->create<ui::Text>(ui::Alignment::LEFTCENTER, getBackendName(window.handles().system))
                ->setTextColor(style::SECONDARY_TEXT_COLOR);
            subscriptions.subscribe(WindowEvent::RESIZED, [id = window.id, bar, separator](const auto &event) {
                if (event.windowId == id) {
                    separator->setSize(style::SEPARATOR_WIDTH / bar->getAspectRatio(), 0.0f);
                }
            });
            bar->show();
        }

    private:
        EventSubscriptions subscriptions;

        static const char *getBackendName(const WindowSystem system) {
            auto presentationSystem = vireo::PresentationSystem::DEFAULT;
            switch (system) {
            case WindowSystem::x11:
                presentationSystem = vireo::PresentationSystem::X11;
                break;
            case WindowSystem::wayland:
                presentationSystem = vireo::PresentationSystem::WAYLAND;
                break;
            default:
                break;
            }

            switch (ctx().getVireo(presentationSystem).getBackend()) {
            case vireo::Backend::VULKAN:
                return "Vulkan";
            case vireo::Backend::DIRECTX:
                return "DirectX";
            default:
                return "Unknown backend";
            }
        }
    };
}
