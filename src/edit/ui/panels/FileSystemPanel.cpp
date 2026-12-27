module etabli.edit.ui.panel.filesystem;

import etabli.ui.alignment;

namespace etabli::edit {
    void FileSystemPanel::eventAttach() {
        Widget::eventAttach();
        tree = create<FileTreeView>(ui::Alignment::FILL);
    }

    void FileSystemPanel::setRoot(
        const std::filesystem::path &root,
        std::shared_ptr<const IgnoreRules> rules,
        std::set<std::filesystem::path> expandedDirectories) {
        tree->setRoot(root, std::move(rules), std::move(expandedDirectories));
    }

    std::set<std::filesystem::path> FileSystemPanel::getExpandedDirectories() const {
        return tree->getExpandedDirectories();
    }

    void FileSystemPanel::setIgnorePatterns(std::shared_ptr<const IgnoreRules> rules) {
        tree->setIgnorePatterns(std::move(rules));
    }

    void FileSystemPanel::refreshDirectories(const std::set<std::filesystem::path> &directories) {
        tree->refreshDirectories(directories);
    }

    void FileSystemPanel::refreshLoadedDirectories() { tree->refreshLoadedDirectories(); }

    void FileSystemPanel::setAllExpanded(const bool expanded) { tree->setAllExpanded(expanded); }
}
