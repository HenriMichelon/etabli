export module etabli.edit.status_bar;

import std;
import vireo;
import etabli.context;
import etabli.edit.events;
import etabli.edit.sources.text_position;
import etabli.edit.ui.theme;
import etabli.edit.version;
import etabli.event_subscriptions;
import etabli.geometry_2d;
import etabli.timer;
import etabli.timers;
import etabli.log;
import etabli.locale;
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
        StatusBar(
            NativeWindow &window,
            const Theme &theme) {
            const auto bar = window.createUiWindow(Rect{0.0f, 0.0f, VECTOR_2D_SCREEN_SIZE, 30.0f});
            bar->setWidget(std::make_shared<ui::Box>(), theme.INSET_CONTAINER, theme.COMPACT_PADDING);
            bar->setFontScale(bar->getFontScale() * theme.SECONDARY_TEXT_SCALE);
            bar->create<ui::Text>(ui::Alignment::LEFTCENTER, GIT_VERSION)->setTextColor(theme.SECONDARY_TEXT_COLOR);
            const auto separatorResource = "color=" + to_string(theme.SEPARATOR_COLOR);
            const auto versionSeparator = bar->create<ui::VLine>(separatorResource, ui::Alignment::LEFT);
            bar->create<ui::Text>(ui::Alignment::LEFTCENTER, getBackendName(window.handles().system))
                ->setTextColor(theme.SECONDARY_TEXT_COLOR);
            const auto messageSeparator = bar->create<ui::VLine>(separatorResource, ui::Alignment::LEFT);
            const auto projectType = bar->create<ui::Text>(ui::Alignment::RIGHTCENTER);
            projectType->setTextColor(theme.SECONDARY_TEXT_COLOR);
            const auto projectSeparator = bar->create<ui::VLine>(separatorResource, ui::Alignment::RIGHT);
            projectSeparator->setVisible(false);
            subscriptions.subscribe(
                PROJECT_TYPE_CHANGED,
                [id = window.id, projectType, projectSeparator](const auto &event) {
                    if (event.windowId == id) {
                        projectType->setText(event.payload);
                        projectSeparator->setVisible(!event.payload.empty());
                    }
                });
            const auto resizeSeparators =
                [bar, versionSeparator, messageSeparator, projectSeparator, width = theme.SEPARATOR_WIDTH] {
                    const auto separatorWidth = width / bar->getAspectRatio();
                    versionSeparator->setSize(separatorWidth, 0.0f);
                    messageSeparator->setSize(separatorWidth, 0.0f);
                    projectSeparator->setSize(separatorWidth, 0.0f);
                };
            resizeSeparators();
            subscriptions.subscribe(WindowEvent::RESIZED, [id = window.id, resizeSeparators](const auto &event) {
                if (event.windowId == id) {
                    resizeSeparators();
                }
            });
            const auto position = bar->create<ui::Text>(ui::Alignment::RIGHTCENTER);
            position->setTextColor(theme.SECONDARY_TEXT_COLOR);
            subscriptions.subscribe(SOURCE_CARET_MOVED, [id = window.id, position](const auto &event) {
                if (event.windowId != id) {
                    return;
                }
                if (event.payload) {
                    const auto line = event.payload->line + 1;
                    const auto column = event.payload->column + 1;
                    position->setText(std::vformat(_T("source_position"), std::make_format_args(line, column)));
                } else {
                    position->setText("");
                }
            });
            const auto message = bar->create<ui::Text>(ui::Alignment::LEFTCENTER);
            subscriptions.subscribe(
                LOG_MESSAGE,
                [this, message, color = theme.SECONDARY_TEXT_COLOR](const auto &event) {
                    const auto level = event.payload.level;
                    const auto &text = event.payload.text;
                    auto textColor = color;
                    if (level >= LogLevel::ERROR) {
                        textColor = Color{1.0f, 0.49f, 0.49f, 1.0f};
                    } else if (level == LogLevel::WARNING) {
                        textColor = Color{1.0f, 0.75f, 0.39f, 1.0f};
                    }
                    message->setTextColor(textColor);
                    message->setText(text.substr(0, text.find_first_of("\r\n")));
                    if (messageTimer) {
                        messageTimer->stop();
                    }
                    messageTimer = ctx().timers.create(15.0f, [message] { message->setText(""); });
                });
            bar->show();
        }

        ~StatusBar() {
            if (messageTimer) {
                messageTimer->stop();
            }
        }

    private:
        std::shared_ptr<Timer> messageTimer;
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
