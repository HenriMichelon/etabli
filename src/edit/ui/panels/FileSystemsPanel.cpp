module etabli.edit.ui.panel.filesystems;

import etabli.context;
import etabli.locale;
import etabli.ui.event;

namespace etabli::edit {
    FileSystemsPanel::FileSystemsPanel(
        const Theme &theme,
        std::filesystem::path root)
        : theme{theme},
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
        files = createTab<FileSystemPanel>(_T("files_tab"), theme);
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
        subscribe(ui::UIEvent::OnSelectItem, id, [this](const auto &event) {
            if (getContent(event.payload.index) == git) {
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
