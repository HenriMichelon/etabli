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

export module etabli.edit.status_bar;

import std;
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
import etabli.ui.style_resource;
import etabli.utils;
import etabli.window_event;

export namespace etabli::edit {
    class StatusBar {
    public:
        StatusBar(
            NativeWindow &window,
            const Theme &theme) {
            const auto bar = window.createUiWindow(Rect{0.0f, 0.0f, VECTOR_2D_SCREEN_SIZE, theme.BAR_HEIGHT});
            bar->setWidget(std::make_shared<ui::Box>(), theme.INSET_CONTAINER);
            bar->getWidget().skipInvisibleChildren(true);
            bar->setFontScale(theme.INTERFACE_FONT_SCALE * theme.SECONDARY_TEXT_SCALE);
            const auto separatorResource = "color=" + to_string(theme.SEPARATOR_COLOR);
            const auto versionSection = bar->create<ui::Widget>(ui::Alignment::LEFT);
            versionSection->setDrawBackground(false);
            const auto versionSeparator = versionSection->create<ui::VLine>(
                separatorResource,
                ui::Alignment::RIGHTCENTER);
            const auto version = versionSection->create<ui::Text>(ui::Alignment::CENTER, GIT_VERSION);
            version->setTextColor(theme.SECONDARY_TEXT_COLOR);
            const auto content = bar->create<ui::Widget>(ui::Alignment::FILL);
            content->setDrawBackground(false);
            content->setPadding(theme.COMPACT_PADDING);
            content->skipInvisibleChildren(true);
            const auto fileType = content->create<ui::Text>(ui::Alignment::RIGHTCENTER);
            fileType->setTextColor(theme.SECONDARY_TEXT_COLOR);
            fileType->setVisible(false);
            const auto fileTypeSeparator = content->create<ui::VLine>(separatorResource, ui::Alignment::RIGHT);
            fileTypeSeparator->setVisible(false);
            const auto resizeSections =
                [bar, versionSection, versionSeparator, version, fileTypeSeparator](const Theme &appearance) {
                    const auto width = appearance.SEPARATOR_WIDTH;
                    const auto padding = appearance.COMPACT_PADDING;
                    const auto separatorWidth = width / bar->getAspectRatio();
                    const auto verticalInset = bar->getWidget().getVBorder() + padding;
                    const auto separatorHeight = std::max(0.0f, bar->getHeight() - 2.0f * verticalInset);
                    versionSeparator->setSize(separatorWidth, separatorHeight);
                    fileTypeSeparator->setSize(separatorWidth, 0.0f);
                    versionSection->setSize(version->getRequestedWidth() + separatorWidth + 2.0f * padding, 0.0f);
                };
            resizeSections(theme);
            subscriptions.subscribe(WindowEvent::RESIZED, [id = window.id, resizeSections, &theme](const auto &event) {
                if (event.windowId == id) {
                    resizeSections(theme);
                }
            });
            const auto position = content->create<ui::Text>(ui::Alignment::RIGHTCENTER);
            position->setTextColor(theme.SECONDARY_TEXT_COLOR);
            subscriptions.subscribe(APPEARANCE_CHANGED, [=](const auto &event) {
                const auto &appearance = event.payload;
                bar->setHeight(appearance.BAR_HEIGHT);
                bar->setFontScale(appearance.INTERFACE_FONT_SCALE * appearance.SECONDARY_TEXT_SCALE);
                content->setPadding(appearance.COMPACT_PADDING);
                for (const auto &text : {version, fileType, position}) {
                    text->setTextColor(appearance.SECONDARY_TEXT_COLOR);
                }
                const auto resource = "color=" + to_string(appearance.SEPARATOR_COLOR);
                for (const auto &separator : {versionSeparator, fileTypeSeparator}) {
                    separator->setResource(std::make_shared<ui::StyleResource>(resource));
                    separator->refresh();
                }
                resizeSections(appearance);
            });
            subscriptions.subscribe(
                SOURCE_CARET_MOVED,
                [id = window.id, position, fileType, fileTypeSeparator](const auto &event) {
                    if (event.windowId != id) {
                        return;
                    }
                    const auto &[caret, detectedType] = event.payload;
                    if (fileType->getText() != detectedType) {
                        fileType->setText(detectedType);
                        fileType->setVisible(!detectedType.empty());
                        fileTypeSeparator->setVisible(!detectedType.empty());
                    }
                    if (caret) {
                        const auto line = caret->line + 1;
                        const auto column = caret->column + 1;
                        position->setText(std::vformat(_T("source_position"), std::make_format_args(line, column)));
                    } else {
                        position->setText("");
                    }
                });
            const auto message = content->create<ui::Text>(ui::Alignment::LEFTCENTER);
            subscriptions.subscribe(LOG_MESSAGE, [this, message, &theme](const auto &event) {
                const auto level = event.payload.level;
                const auto &text = event.payload.text;
                auto textColor = theme.SECONDARY_TEXT_COLOR;
                if (level >= LogLevel::ERROR) {
                    textColor = theme.ERROR_TEXT_COLOR;
                } else if (level == LogLevel::WARNING) {
                    textColor = theme.WARNING_TEXT_COLOR;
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
    };
}
