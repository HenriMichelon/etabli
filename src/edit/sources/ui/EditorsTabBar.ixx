export module etabli.edit.sources.editors_tab_bar;

import std;
import etabli.edit.sources.source_editor;
import etabli.ui.button;
import etabli.types;
import etabli.ui.core;
import etabli.ui.tab_bar;
import etabli.ui.text;
import etabli.ui.tooltip;

export namespace etabli::edit {
    struct EditorTab {
        std::shared_ptr<SourceEditor> source;
        std::shared_ptr<ui::Text> modified;
        std::shared_ptr<ui::Tooltip> tooltip;
    };

    class EditorsTabBar : public ui::Widget {
    public:
        EditorsTabBar(ui::TooltipManager &tooltips);

        void onAttach() override;
        std::shared_ptr<SourceEditor> findEditor(const std::filesystem::path &path) const;
        void addEditor(const std::filesystem::path &path,
                       const std::shared_ptr<SourceEditor> &source);
        void focusEditor(const std::filesystem::path &path);
        void saveActive();
        void findActive(bool replace);
        void closeActive();

    private:
        ui::TooltipManager &tooltips;
        std::shared_ptr<ui::TabBar> tabBar;
        std::shared_ptr<ui::Widget> content;
        std::map<std::filesystem::path, EditorTab> editors;
        std::vector<std::filesystem::path> focusHistory;
        std::optional<std::filesystem::path> activePath;
        std::shared_ptr<ui::Button> saveButton;
        bool confirmingClose{false};

        int32 findTab(const std::filesystem::path &path) const;
        void publishPosition() const;
        bool save(const std::filesystem::path &path);
        void requestClose(const std::filesystem::path &path);
        void closeEditor(const std::filesystem::path &path);
    };
}
