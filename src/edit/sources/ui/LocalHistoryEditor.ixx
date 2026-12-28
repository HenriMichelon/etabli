export module etabli.edit.sources.local_history_editor;

import std;
import etabli.edit.sources.source_editor_widget;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.tree_view;

export namespace etabli::edit {
    struct LocalHistorySelection {
        std::filesystem::path target;
        std::filesystem::path snapshot;
    };

    class LocalHistoryEditor : public ui::Widget {
    public:
        using Restore = std::function<void(const std::filesystem::path &, const std::filesystem::path &)>;

        LocalHistoryEditor(
            const std::filesystem::path &root,
            const std::filesystem::path &path,
            Restore restore);

        void onAttach() override;
        void onResize() override;
        void refresh();

    private:
        std::filesystem::path root;
        std::filesystem::path path;
        Restore restore;
        bool directory{};
        std::shared_ptr<ui::TreeView> tree;
        std::shared_ptr<ui::Button> restoreButton;
        std::shared_ptr<TextEditor> preview;
        LocalHistorySelection selection;

        void selectVersion(const LocalHistorySelection &version);
    };
}
