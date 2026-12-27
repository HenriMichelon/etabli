module etabli.edit.ui.panel.log;

import std;
import etabli.edit.events;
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
        if (&focusedWidget == this && Keymap::match(ShortcutContext::LOG, key) == ShortcutCommand::COPY) {
            copyOutput();
            return true;
        }
        return false;
    }

    void LogPanel::append(const LogMessage &message) {
        messages.push_back(message);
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
            text += messages[index].line;
        }
        if (!text.empty()) {
            getNativeWindow().setClipboardText(std::move(text));
        }
    }

    void LogPanel::updateOutput() {
        std::string text;
        std::vector<std::size_t> lineIds;
        auto id = firstLineId;
        for (const auto &message : messages) {
            if (!lineIds.empty()) {
                text += '\n';
            }
            const auto color = message.level >= LogLevel::ERROR     ? Color{1.0f, 0.49f, 0.49f, 1.0f}
                               : message.level == LogLevel::WARNING ? Color{1.0f, 0.75f, 0.39f, 1.0f}
                                                                    : theme.SECONDARY_TEXT_COLOR;
            text += "[color=" + to_string(color) + "]";
            lineIds.push_back(id);
            for (const char character : message.line) {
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
            text += "[/color]";
            ++id;
        }
        output->setSelectableText(text, std::move(lineIds));
        if (output->getSelectedLineIds().empty()) {
            output->scrollToBottom();
        }
    }
}
