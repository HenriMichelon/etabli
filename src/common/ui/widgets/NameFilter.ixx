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

export module etabli.ui.name_filter;

import std;
import etabli.ui.core;
import etabli.ui.text_edit;

export namespace etabli::ui {
    class NameFilter {
    public:
        void attach(
            Window &window,
            Widget &content,
            float height,
            std::function<void()> changed);
        void detach();
        bool input(
            Window &window,
            const std::string &text);
        bool clear();
        bool hasFocus() const;
        bool matches(std::string_view name) const;

    private:
        std::shared_ptr<TextEdit> field;
        std::weak_ptr<Widget> previousFocus;
        std::string text;
        std::string foldedText;
        std::function<void()> changed;

        void setText(const std::string &value);
        void apply(const std::string &value);
    };
}
