export module etabli.edit.ui.file_tree_view;

import std;
import etabli.geometry_2d;
import etabli.window_event;
import etabli.edit.ignore_rules;
import etabli.ui.tree_view;

export namespace etabli::edit {
    struct FileTreeEntry {
        std::filesystem::path path;
        bool directory;
    };

    class FileTreeView : public ui::TreeView {
    public:
        void eventAttach() override;
        bool eventMouseDown(
            MouseButton button,
            float x,
            float y) override;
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
        std::filesystem::path root;
        std::map<std::filesystem::path, Color> gitColors;
        std::vector<std::shared_ptr<Item>> contextSelection;
        std::shared_ptr<const IgnoreRules> ignores;
        std::map<std::filesystem::path, std::size_t> pending;
        std::set<std::filesystem::path> loaded;
        std::set<std::filesystem::path> pendingExpansion;
        std::size_t nextRequest{0};
        bool expandingAll{false};

        void updateGitColors(const std::list<std::shared_ptr<Item>> &items) const;
        Color gitColor(const std::filesystem::path &path) const;
        void requestListing(const std::filesystem::path &directory);
        void acceptListing(
            const std::filesystem::path &directory,
            std::size_t request,
            const std::vector<FileTreeEntry> &entries);
        void expandDirectories(const std::list<std::shared_ptr<Item>> &items);
        void forgetDirectory(const std::filesystem::path &directory);
        std::shared_ptr<Item> findDirectory(const std::filesystem::path &directory) const;
    };
}
