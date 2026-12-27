export module etabli.edit.sources.diff_editor;

import std;
import etabli.edit.ui.theme;
import etabli.ui.core;
import etabli.ui.tree_view;

export namespace etabli::edit {
    class DiffEditor : public ui::Widget {
    public:
        DiffEditor(
            const std::filesystem::path &file,
            const Theme &theme);

        void setDiff(const std::string &diff);

    private:
        const Theme &theme;
        std::shared_ptr<ui::TreeView> lines;
    };
}
