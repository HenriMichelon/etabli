export module etabli.edit.sources.editors_tab_bar;

import std;
import etabli.edit.sources.source_editor_widget;
import etabli.types;
import etabli.ui.core;
import etabli.ui.tab_bar;
import etabli.ui.tooltip;

export namespace etabli::edit {
    struct EditorTab {
        std::shared_ptr<TextEditor> editor;
        std::shared_ptr<ui::Tooltip> tooltip;
    };

    class EditorsTabBar : public ui::Widget {
    public:
        EditorsTabBar(ui::TooltipManager &tooltips);

        void onAttach() override;
        std::shared_ptr<TextEditor> findEditor(const std::filesystem::path &path) const;
        void addEditor(
            const std::filesystem::path &path,
            const std::shared_ptr<TextEditor> &editor);
        void focusEditor(const std::filesystem::path &path);

    private:
        ui::TooltipManager &tooltips;
        std::shared_ptr<ui::TabBar> tabBar;
        std::shared_ptr<ui::Widget> content;
        std::map<std::filesystem::path, EditorTab> editors;
        std::vector<std::filesystem::path> focusHistory;
        std::shared_ptr<TextEditor> activeEditor;
        bool confirmingClose{false};

        int32 findTab(const std::filesystem::path &path) const;
        void requestClose(const std::filesystem::path &path);
        void closeEditor(const std::filesystem::path &path);
    };
}
