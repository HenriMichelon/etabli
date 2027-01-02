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

module etabli.edit.ui.panel.log;

import std;
import etabli.edit.events;
import etabli.edit.sources.lsp_types;
import etabli.ui.rich_text_area;
import etabli.window_event;
import etabli.event_manager;
import etabli.edit.ui.theme;
import etabli.ui.tooltip;
import etabli.edit.keymap;
import etabli.context;
import etabli.edit.sources.editor_font;
import etabli.edit.ui.widgets;
import etabli.geometry_2d;
import etabli.locale;
import etabli.log;
import etabli.native_window;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.event;
import etabli.utils;

namespace etabli::edit {
    LogPanel::LogPanel(
        const Theme &theme,
        ui::TooltipManager &tooltips,
        bool listenToApplicationLog)
        : theme{theme},
          tooltips{tooltips},
          listenToApplicationLog{listenToApplicationLog} {}

    void LogPanel::setOnHiddenLine(std::function<void()> callback) { onHiddenLine = std::move(callback); }

    void LogPanel::setOnSourceLink(std::function<void(const SymbolLocation &)> callback) {
        onSourceLink = std::move(callback);
    }

    void LogPanel::onAttach() {
        allowFocus = true;
        setTabStop(false);
        setFont(loadEditorFont());
        setFontScale(Theme::LOG_FONT_SCALE);
        const auto toolbar = create<ui::Widget>(ui::Alignment::LEFT);
        toolbar->setSize(Widgets::ICON_SIZE, 0.0f);
        const Widgets widgets{theme};
        const auto clear = widgets.addIconButton(*toolbar, "trash.svg", ui::Alignment::TOPCENTER);
        tooltips.add(clear, _T("log_clear"), false);
        subscribe(ui::UIEvent::OnClick, clear->id, [this](const auto &) { clearOutput(); });

        const auto copy = widgets.addIconButton(*toolbar, "copy.svg", ui::Alignment::TOPCENTER);
        tooltips.add(copy, _T("log_copy"), false);
        subscribe(ui::UIEvent::OnClick, copy->id, [this](const auto &) { copyOutput(); });

        output = create<ui::RichTextArea>(theme.INSET_CONTAINER, ui::Alignment::FILL);
        output->setResources("");
        subscribe(ui::UIEvent::OnLink, output->id, [this](const auto &event) {
            activateSourceLink(event.payload.target);
        });
        if (listenToApplicationLog) {
            subscribe(LOG_MESSAGE, [this](const auto &event) { append(event.payload); });
        }
    }

    void LogPanel::onDetach() {
        output.reset();
        refreshQueued = false;
    }

    void LogPanel::onShow() {
        if (output) {
            updateOutput();
        }
    }

    bool LogPanel::onShortcutKey(
        const Key &key,
        const Widget &focusedWidget) {
        if (output && (&focusedWidget == this || &focusedWidget == output.get()) &&
            Keymap::match(ShortcutContext::LOG, key) == ShortcutCommand::COPY) {
            copyOutput();
            return true;
        }
        return false;
    }

    void LogPanel::append(
        const LogMessage &message,
        std::optional<SymbolLocation> location) {
        messages.push_back({message, std::move(location)});
        if (messages.size() > HISTORY_LIMIT) {
            messages.pop_front();
            ++firstLineId;
        }
        if (!isVisible()) {
            if (onHiddenLine) {
                onHiddenLine();
            }
            return;
        }
        if (refreshQueued) {
            return;
        }
        refreshQueued = true;
        ctx().defer.push([panel = weak_from_this(), area = std::weak_ptr{output}] {
            const auto owner = std::static_pointer_cast<LogPanel>(panel.lock());
            const auto active = area.lock();
            if (owner && active && owner->output == active) {
                owner->refreshQueued = false;
                if (owner->isVisible()) {
                    owner->updateOutput();
                } else if (owner->onHiddenLine) {
                    owner->onHiddenLine();
                }
            }
        });
    }

    void LogPanel::clearOutput() {
        firstLineId += messages.size();
        messages.clear();
        output->setText("");
    }

    void LogPanel::copyOutput() const {
        const auto &selected = output->getSelectedLineIds();
        std::string text;
        for (std::size_t index = 0; index < messages.size(); ++index) {
            if (!selected.empty() && !selected.contains(firstLineId + index)) {
                continue;
            }
            if (!text.empty()) {
                text += '\n';
            }
            text += messages[index].message.line;
        }
        if (!text.empty()) {
            getNativeWindow().setClipboardText(std::move(text));
        }
    }

    void LogPanel::activateSourceLink(const std::string_view target) const {
        if (!onSourceLink || target.empty()) {
            return;
        }
        auto id = std::size_t{};
        const auto end = target.data() + target.size();
        const auto result = std::from_chars(target.data(), end, id);
        if (result.ec != std::errc{} || result.ptr != end || id < firstLineId || id - firstLineId >= messages.size()) {
            return;
        }
        if (const auto &location = messages[id - firstLineId].location) {
            onSourceLink(*location);
        }
    }

    void LogPanel::updateOutput() {
        std::string text;
        std::vector<std::size_t> lineIds;
        auto id = firstLineId;
        for (const auto &[message, location] : messages) {
            if (!lineIds.empty()) {
                text += '\n';
            }
            const auto color = message.level >= LogLevel::ERROR     ? theme.ERROR_TEXT_COLOR
                               : message.level == LogLevel::WARNING ? theme.WARNING_TEXT_COLOR
                                                                    : theme.SECONDARY_TEXT_COLOR;
            text += "[color=" + to_string(color) + "]";
            const auto appendText = [&](const std::string_view value) {
                for (const char character : value) {
                    if (character == '\r') {
                        continue;
                    }
                    text += character;
                    if (character == '[') {
                        text += "\xE2\x80\x8B";
                    } else if (character == '\n') {
                        lineIds.push_back(id);
                    }
                }
            };
            const auto appendLink = [&](const std::string_view reference) {
                text += "[url=" + std::to_string(id) + "]";
                appendText(reference);
                text += "[/url]";
            };

            lineIds.push_back(id);
            const std::string_view line{message.line};
            if (location && onSourceLink) {
                const auto filenameUtf8 = location->path.filename().u8string();
                const std::string filename{filenameUtf8.begin(), filenameUtf8.end()};
                const auto row = std::to_string(location->line + 1);
                const auto colonReference = filename + ':' + row;
                const auto parenthesizedReference = filename + '(' + row;
                const auto colonPosition = line.find(colonReference);
                const auto parenthesisPosition = line.find(parenthesizedReference);

                if (colonPosition != std::string_view::npos) {
                    appendText(line.substr(0, colonPosition));
                    appendLink(line.substr(colonPosition, colonReference.size()));
                    appendText(line.substr(colonPosition + colonReference.size()));
                } else if (parenthesisPosition != std::string_view::npos) {
                    const auto end = line.find(')', parenthesisPosition + parenthesizedReference.size());
                    const auto length = end == std::string_view::npos ? parenthesizedReference.size()
                                                                      : end - parenthesisPosition + 1;
                    appendText(line.substr(0, parenthesisPosition));
                    appendLink(line.substr(parenthesisPosition, length));
                    appendText(line.substr(parenthesisPosition + length));
                } else {
                    appendText(line);
                    text += " ";
                    appendLink(colonReference);
                }
            } else {
                appendText(line);
            }
            text += "[/color]";
            ++id;
        }
        output->setSelectableText(text, std::move(lineIds));
        if (output->getSelectedLineIds().empty()) {
            output->scrollToBottom();
        }
    }
}
