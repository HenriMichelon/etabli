export module etabli.edit.ui.panel.main;

import std;
import etabli.directory_watcher;
import etabli.edit.ignore_rules;
import etabli.edit.preferences;
import etabli.edit.ui.panel.filesystem;
import etabli.edit.ui.panel.git;
import etabli.edit.ui.theme;
import etabli.timer;
import etabli.ui.tab_container;
import etabli.ui.tooltip;

export namespace etabli::edit {
    class MainPanel : public ui::TabContainer {
    public:
        MainPanel(
            const Theme &theme,
            const Preferences &preferences,
            ui::TooltipManager &tooltips,
            std::filesystem::path root,
            std::set<std::filesystem::path> expandedDirectories,
            GitPanel::OpenFile openFile);
        ~MainPanel() override;
        void eventAttach() override;
        void onDetach() override;
        std::set<std::filesystem::path> getExpandedDirectories() const;

    private:
        const Theme &theme;
        const Preferences &preferences;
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
