export module etabli.edit.ui.panel.filesystem;

import std;
import etabli.edit.ignore_rules;
import etabli.edit.ui.file_tree_view;
import etabli.ui.core;

export namespace etabli::edit {
    class FileSystemPanel : public ui::Widget {
    public:
        void eventAttach() override;
        void setRoot(
            const std::filesystem::path &root,
            std::shared_ptr<const IgnoreRules> rules,
            std::set<std::filesystem::path> expandedDirectories);
        std::set<std::filesystem::path> getExpandedDirectories() const;
        void setIgnorePatterns(std::shared_ptr<const IgnoreRules> rules);
        void refreshDirectories(const std::set<std::filesystem::path> &directories);
        void refreshLoadedDirectories();
        void setAllExpanded(bool expanded);

    private:
        std::shared_ptr<FileTreeView> tree;
    };
}
