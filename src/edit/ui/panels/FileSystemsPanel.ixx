export module etabli.edit.ui.panel.filesystems;

import std;
import etabli.directory_watcher;
import etabli.edit.ignore_rules;
import etabli.edit.ui.panel.filesystem;
import etabli.edit.ui.panel.git;
import etabli.edit.ui.theme;
import etabli.timer;
import etabli.ui.tab_container;

export namespace etabli::edit {
    class FileSystemsPanel : public ui::TabContainer {
    public:
        FileSystemsPanel(
            const Theme &theme,
            std::filesystem::path root);
        ~FileSystemsPanel() override;
        void eventAttach() override;

    private:
        const Theme &theme;
        const std::filesystem::path root;
        std::shared_ptr<FileSystemPanel> files;
        std::shared_ptr<GitPanel> git;
        std::unique_ptr<DirectoryWatcher> watcher;
        std::shared_ptr<Timer> timer;
        std::shared_ptr<const IgnoreRules> ignores;

        void pollChanges();
    };
}
