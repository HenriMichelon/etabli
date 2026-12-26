module etabli.edit.ui.panel.filesystems;

import etabli.context;
import etabli.edit.ui.widgets;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.event;
import etabli.ui.tab_bar;

namespace etabli::edit {
    FileSystemsPanel::FileSystemsPanel(
        const Theme &theme,
        ui::TooltipManager &tooltips,
        std::filesystem::path root)
        : theme{theme},
          tooltips{tooltips},
          root{std::move(root)} {}

    FileSystemsPanel::~FileSystemsPanel() {
        if (timer) {
            timer->stop();
        }
    }

    void FileSystemsPanel::eventAttach() {
        TabContainer::eventAttach();
        setResources("");
        setTabBarHeight(30.0f);
        const Widgets widgets{theme};
        const auto bar = getTabBar();
        const auto expand = widgets.addIconButton(*bar, "expand-all.svg", ui::Alignment::RIGHTCENTER);
        const auto collapse = widgets.addIconButton(*bar, "collapse-all.svg", ui::Alignment::RIGHTCENTER);
        expand->setSize(27.0f, 27.0f);
        collapse->setSize(27.0f, 27.0f);
        tooltips.add(expand, _T("hint_expand_all"), true);
        tooltips.add(collapse, _T("hint_collapse_all"), true);
        files = createTab<FileSystemPanel>(_T("files_tab"));
        git = createTab<GitPanel>(_T("git_tab"));
        ignores = std::make_shared<IgnoreRules>(root);
        if (!root.empty()) {
            watcher = std::make_unique<DirectoryWatcher>(
                root,
                DirectoryWatcher::Options{
                    .ignoredPaths = ignores->getPatterns(),
                    .alwaysInclude = {".git/HEAD", ".git/index", ".git/logs/HEAD", ".gitignore", ".editignore"}});
        }
        files->setRoot(root, ignores);
        git->reload(root);
        subscribe(ui::UIEvent::OnClick, expand->id, [this](const auto &) {
            if (getSelectedContent() == files) {
                files->setAllExpanded(true);
            }
        });
        subscribe(ui::UIEvent::OnClick, collapse->id, [this](const auto &) {
            if (getSelectedContent() == files) {
                files->setAllExpanded(false);
            }
        });
        subscribe(ui::UIEvent::OnSelectItem, id, [this, expand, collapse](const auto &) {
            const auto filesSelected = getSelectedContent() == files;
            expand->setEnabled(filesSelected);
            collapse->setEnabled(filesSelected);
            if (getSelectedContent() == git) {
                git->reload(root);
            }
        });
        pollChanges();
    }

    void FileSystemsPanel::pollChanges() {
        git->updateStatus();
        if (watcher) {
            if (const auto batch = watcher->takeChanges()) {
                const auto rulesChanged = batch->rescan || std::ranges::any_of(batch->changes, [](const auto &change) {
                                              return change.path == ".gitignore" || change.path == ".editignore";
                                          });
                const auto updatedRules = rulesChanged ? std::make_shared<IgnoreRules>(root) : ignores;
                std::set<std::filesystem::path> directories;
                for (const auto &change : batch->changes) {
                    if (!change.path.starts_with(".git/") && change.kinds != DirectoryWatcher::MODIFIED) {
                        const auto path = root /
                                          std::filesystem::path{std::u8string{change.path.begin(), change.path.end()}};
                        directories.insert(path.parent_path());
                        if (change.directory) {
                            directories.insert(path);
                        }
                    }
                }
                if (updatedRules->getPatterns() != ignores->getPatterns()) {
                    ignores = updatedRules;
                    watcher->setIgnoredPaths(ignores->getPatterns());
                    files->setIgnorePatterns(ignores);
                } else if (batch->rescan) {
                    files->refreshLoadedDirectories();
                } else {
                    files->refreshDirectories(directories);
                }
                git->reload(root);
            }
        }
        timer = ctx().timers.create(0.25f, [this] { pollChanges(); });
    }
}
