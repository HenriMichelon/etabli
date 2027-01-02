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

export module etabli.edit.ui.dialog.search;

import std;
import etabli.ui;
import etabli.ui.button;
import etabli.ui.check_box;
import etabli.edit.sources.text_search;
import etabli.timer;
import etabli.types;
import etabli.window_event;
import etabli.edit.project_preferences;
import etabli.edit.ui.theme;

export namespace etabli::edit {

    class SearchDialog : public ui::ModalDialog {
    public:
        enum class Kind { TEXT, SYMBOLS, FILES, USAGES };

        struct Result {
            std::string name;
            std::string detail;
            std::function<void()> open;
            std::string container{};
            std::optional<TextSearchOccurrence> occurrence;
            std::string notice;
        };

        using Results = std::vector<Result>;
        using Reply = std::function<void(Results)>;
        using Search = std::function<void(
            Kind,
            const std::string &,
            const SearchProjectPreferences &,
            const std::optional<std::string> &,
            const Reply &)>;
        using Apply = std::function<std::string(const std::vector<TextSearchOccurrence> &)>;
        using Remember = std::function<void(const std::string &, const SearchProjectPreferences &)>;

        SearchDialog(
            const Theme &theme,
            ui::TooltipManager &tooltipManager,
            Kind kind,
            const std::string &query,
            SearchProjectPreferences options,
            Search search,
            Remember remember = {},
            const std::string &directory = {},
            Apply apply = {});

        void selectTab(Kind tab) const;

        std::stop_token getSearchToken() const { return searchStop.get_token(); }

        void onAttach() override;

        void onShow() override;

        void onDetach() override;

        bool onShortcutKey(const Key &key) override;

    private:
        const Theme theme;
        ui::TooltipManager &tooltipManager;
        Kind kind;
        const std::string initialQuery;
        const std::string directory;
        SearchProjectPreferences options;
        Search search;
        Remember remember;
        Apply apply;
        std::shared_ptr<ui::Widget> replaceControls;
        std::shared_ptr<ui::Widget> regexControl;
        std::shared_ptr<ui::CheckBox> replaceMode;
        std::shared_ptr<ui::TextEdit> replacement;
        std::shared_ptr<ui::Button> applyButton;
        std::vector<std::pair<TextSearchOccurrence, std::shared_ptr<ui::CheckBox>>> replacementRows;
        std::string replacementError;
        std::shared_ptr<ui::TabBar> tabs;
        std::shared_ptr<ui::TextEdit> query;
        std::shared_ptr<ui::PopupMenu> historyMenu;
        std::shared_ptr<ui::ListBox> results;
        std::shared_ptr<ui::Widget> scopeFilters;
        std::shared_ptr<ui::Text> directoryScope;
        std::shared_ptr<ui::Widget> textHeader;
        std::shared_ptr<ui::Widget> symbolHeader;
        std::shared_ptr<etabli::Timer> clickTimer;
        etabli::int32 lastClicked{ui::List::NO_SELECTION};
        std::shared_ptr<ui::Text> status;
        bool closing{};
        std::vector<std::shared_ptr<ui::Tooltip>> tooltips;
        std::stop_source searchStop;
        std::size_t generation{};
        std::string requestedQuery;
        std::optional<std::string> requestedReplacement;

        void createFilters(ui::Widget &content);
        void updateScope();
        bool isReplacing() const;
        void applyReplacement();
        void addReplacementRows(
            const Results &entries,
            float rowHeight);
        void showHistory(const ui::Widget &anchor);
        void dismissHistory();
        void refreshResults();
        void displayResults(const Results &entries);
        void addTextColumns(
            ui::Widget &row,
            const std::string &location,
            const std::string &excerpt) const;
        std::shared_ptr<ui::Widget> addColumn(
            ui::Widget &row,
            const std::string &text,
            float width = 0.0f) const;
        void addSymbolColumns(
            ui::Widget &row,
            const std::string &name,
            const std::string &container,
            const std::string &uri) const;
        void clickResult(etabli::int32 index);
        void scrollToResult(etabli::int32 index) const;
        void activate();
    };

}
