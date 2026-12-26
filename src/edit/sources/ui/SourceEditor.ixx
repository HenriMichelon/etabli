export module etabli.edit.sources.source_editor;

import std;
import etabli.edit.sources.search_bar;
import etabli.edit.sources.source_editor_widget;
import etabli.ui.core;
import etabli.ui.tooltip;

export namespace etabli::edit {
    class SourceEditor : public ui::Widget {
    public:
        SourceEditor(const std::filesystem::path &path,
                     ui::TooltipManager &tooltips);

        void onAttach() override;
        void onDetach() override;
        const auto &getTextEditor() const { return editor; }
        void find(bool replace);
        void documentChanged();
        void removeTooltips();
        bool save();

    private:
        std::filesystem::path path;
        ui::TooltipManager &tooltips;
        std::shared_ptr<TextEditor> editor;
        std::shared_ptr<SearchBar> searchBar;
        std::string onDisk;
        std::vector<std::string> savedLines;

        std::string diskText(const std::string &text) const;
        void writeFile(const std::string &text);
    };
}
