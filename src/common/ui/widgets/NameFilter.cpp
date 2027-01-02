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

module;

#include <unicode/unistr.h>

module etabli.ui.name_filter;

import std;
import etabli.native_window;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.text_edit;
import etabli.window_event;

namespace etabli::ui {
    namespace {
        std::string fold(std::string_view text) {
            std::string result;
            icu::UnicodeString::fromUTF8(text).foldCase().toUTF8String(result);
            return result;
        }
    }

    void NameFilter::attach(
        Window &window,
        Widget &content,
        float height,
        std::function<void()> changed) {
        this->changed = std::move(changed);
        content.skipInvisibleChildren(true);
        field = content.create<TextEdit>(std::format("height={}", height), Alignment::TOP, std::string{}, true);
        field->setVisible(false);
        window.subscribe(UIEvent::OnTextChange, field->id, [this](const auto &event) {
            if (!field || field->getText() != event.payload.text) {
                return;
            }
            if (event.payload.text.empty()) {
                clear();
            } else {
                apply(event.payload.text);
            }
        });
    }

    void NameFilter::detach() {
        previousFocus.reset();
        field.reset();
        text.clear();
        foldedText.clear();
        changed = {};
    }

    bool NameFilter::input(
        Window &window,
        const std::string &input) {
        const auto modifiers = window.getNativeWindow().getInputModifiers();
        if (!field || input.empty() || modifiers.ctrl || modifiers.super ||
            std::ranges::any_of(input, [](unsigned char character) { return character < 32 || character == 127; })) {
            return false;
        }
        previousFocus = window.getFocusedWidget();
        field->setVisible(true);
        field->setFocus();
        setText(field->getText() + input);
        return true;
    }

    bool NameFilter::clear() {
        if (!field || text.empty()) {
            return false;
        }
        const auto hadFocus = hasFocus();
        setText({});
        if (hadFocus) {
            if (const auto previous = previousFocus.lock(); previous && previous->isAttached()) {
                previous->setFocus();
            }
        }
        previousFocus.reset();
        return true;
    }

    bool NameFilter::hasFocus() const { return field && field->isFocused(); }

    void NameFilter::setText(const std::string &value) {
        field->setText(value);
        field->setCaretAtEnd();
        field->setVisible(!value.empty());
        apply(value);
    }

    void NameFilter::apply(const std::string &value) {
        if (text == value) {
            return;
        }
        text = value;
        foldedText = fold(text);
        if (changed) {
            changed();
        }
    }

    bool NameFilter::matches(std::string_view name) const {
        return foldedText.empty() || fold(name).contains(foldedText);
    }
}
