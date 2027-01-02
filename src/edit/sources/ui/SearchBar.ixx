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

export module etabli.edit.sources.search_bar;

import std;
import etabli.edit.sources.source_editor_widget;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.ui.text_edit;
import etabli.ui.toggle_button;
import etabli.ui.tooltip;
import etabli.window_event;

export namespace etabli::edit {
    class SearchBar : public ui::Panel {
    public:
        SearchBar(
            TextEditor &editor,
            ui::TooltipManager &tooltips);

        void onAttach() override;
        void open(bool replace);
        void close();
        void removeTooltips();
        void documentChanged();
        bool onShortcutKey(
            const Key &key,
            const ui::Widget &focusedWidget) override;

    private:
        struct Match {
            std::size_t offset;
            std::size_t length;
            TextEditor::SearchRange range;
            std::string replacement;
        };

        TextEditor &editor;
        ui::TooltipManager &tooltips;
        std::shared_ptr<ui::Panel> replaceRow;
        std::shared_ptr<ui::TextEdit> query;
        std::shared_ptr<ui::TextEdit> replacement;
        std::shared_ptr<ui::ToggleButton> expand;
        std::shared_ptr<ui::ToggleButton> matchCase;
        std::shared_ptr<ui::ToggleButton> wholeWord;
        std::shared_ptr<ui::ToggleButton> regex;
        std::shared_ptr<ui::Text> result;
        std::shared_ptr<ui::Button> previous;
        std::shared_ptr<ui::Button> next;
        std::shared_ptr<ui::Button> replaceOne;
        std::shared_ptr<ui::Button> replaceAll;
        std::vector<std::shared_ptr<ui::Tooltip>> hints;
        std::vector<Match> matches;
        std::optional<std::size_t> current;
        bool active{};
        bool invalidPattern{};

        void setReplacing(bool replacing);
        void refreshMatches(bool forReplacement = false);
        void updateControls() const;
        void select(
            std::size_t index,
            bool navigate = false);
        void navigate(bool forward);
        void replace(bool all);
    };
}
