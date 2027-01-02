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

export module etabli.ui.dialog_button;

import std;
import etabli.ui.core;

export namespace etabli::ui {

    /** Content of a dialog button */
    class DialogButton {
    public:
        enum class IconPosition { LEFT, RIGHT };

        DialogButton(
            const std::string &text = "",
            const std::shared_ptr<Widget> &icon = nullptr,
            IconPosition position = IconPosition::LEFT);

        const auto &getText() const { return text; }

        const auto &getIcon() const { return icon; }

        auto getIconPosition() const { return position; }

        static std::vector<DialogButton> fromLabels(const std::vector<std::string> &labels);
        static void validate(const std::vector<DialogButton> &buttons);

    private:
        std::string text;
        std::shared_ptr<Widget> icon;
        IconPosition position;
    };

}
