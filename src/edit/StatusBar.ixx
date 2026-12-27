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
import etabli.ui.core;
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
            bar->setWidget(std::make_shared<ui::Box>(), theme.INSET_CONTAINER);
            bar->getWidget().skipInvisibleChildren(true);
            bar->setFontScale(bar->getFontScale() * theme.SECONDARY_TEXT_SCALE);
            const auto separatorResource = "color=" + to_string(theme.SEPARATOR_COLOR);
            const auto versionSection = bar->create<ui::Widget>(ui::Alignment::LEFT);
            versionSection->setDrawBackground(false);
            const auto versionSeparator = versionSection->create<ui::VLine>(
                separatorResource,
                ui::Alignment::RIGHTCENTER);
            const auto version = versionSection->create<ui::Text>(ui::Alignment::CENTER, GIT_VERSION);
            version->setTextColor(theme.SECONDARY_TEXT_COLOR);
            const auto projectSection = bar->create<ui::Widget>(ui::Alignment::RIGHT);
            projectSection->setDrawBackground(false);
            const auto projectSeparator = projectSection->create<ui::VLine>(
                separatorResource,
                ui::Alignment::LEFTCENTER);
            const auto projectType = projectSection->create<ui::Text>(ui::Alignment::CENTER);
            projectType->setTextColor(theme.SECONDARY_TEXT_COLOR);
            projectSection->setVisible(false);
            const auto content = bar->create<ui::Widget>(ui::Alignment::FILL);
            content->setDrawBackground(false);
            content->setPadding(theme.COMPACT_PADDING);
            content->create<ui::Text>(ui::Alignment::LEFTCENTER, getBackendName(window.handles().system))
                ->setTextColor(theme.SECONDARY_TEXT_COLOR);
            const auto messageSeparator = content->create<ui::VLine>(separatorResource, ui::Alignment::LEFT);
            const auto resizeSections = [bar,
                                         versionSection,
                                         versionSeparator,
                                         version,
                                         projectSection,
                                         projectSeparator,
                                         projectType,
                                         messageSeparator,
                                         width = theme.SEPARATOR_WIDTH,
                                         padding = theme.COMPACT_PADDING] {
                const auto separatorWidth = width / bar->getAspectRatio();
                const auto verticalInset = bar->getWidget().getVBorder() + padding;
                const auto separatorHeight = std::max(0.0f, bar->getHeight() - 2.0f * verticalInset);
                versionSeparator->setSize(separatorWidth, separatorHeight);
                projectSeparator->setSize(separatorWidth, separatorHeight);
                messageSeparator->setSize(separatorWidth, 0.0f);
                versionSection->setSize(version->getRequestedWidth() + separatorWidth + 2.0f * padding, 0.0f);
                projectSection->setSize(projectType->getRequestedWidth() + separatorWidth + 2.0f * padding, 0.0f);
            };
            resizeSections();
            subscriptions.subscribe(
                PROJECT_TYPE_CHANGED,
                [id = window.id, projectType, projectSection, resizeSections](const auto &event) {
                    if (event.windowId == id) {
                        projectType->setText(event.payload);
                        resizeSections();
                        projectSection->setVisible(!event.payload.empty());
                    }
                });
            subscriptions.subscribe(WindowEvent::RESIZED, [id = window.id, resizeSections](const auto &event) {
                if (event.windowId == id) {
                    resizeSections();
                }
            });
            const auto position = content->create<ui::Text>(ui::Alignment::RIGHTCENTER);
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
            const auto message = content->create<ui::Text>(ui::Alignment::LEFTCENTER);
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
