export module etabli.edit.ui.panel.filesystems;

import std;
import etabli.directory_watcher;
import etabli.edit.ignore_rules;
import etabli.edit.ui.panel.filesystem;
import etabli.edit.ui.panel.git;
import etabli.edit.ui.theme;
import etabli.timer;
import etabli.ui.tab_container;
import etabli.ui.tooltip;

export namespace etabli::edit {
    class FileSystemsPanel : public ui::TabContainer {
    public:
        FileSystemsPanel(
            const Theme &theme,
            ui::TooltipManager &tooltips,
            std::filesystem::path root,
            std::set<std::filesystem::path> expandedDirectories,
            GitPanel::OpenFile openFile);
        ~FileSystemsPanel() override;
        void eventAttach() override;
        void onDetach() override;
        std::set<std::filesystem::path> getExpandedDirectories() const;

    private:
        const Theme &theme;
        ui::TooltipManager &tooltips;
        const std::filesystem::path root;
        std::set<std::filesystem::path> expandedDirectories;
        GitPanel::OpenFile openFile;
        std::shared_ptr<FileSystemPanel> files;
        std::shared_ptr<GitPanel> git;
        std::unique_ptr<DirectoryWatcher> watcher;
        std::shared_ptr<Timer> timer;
        std::shared_ptr<const IgnoreRules> ignores;

        void pollChanges();
    };
}
