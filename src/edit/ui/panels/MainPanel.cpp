/*
 * GNU LGPL v3 with AI Restrictions
 * Copyright (c) 2026-present, Henri Michelon
 *
 * This software is licensed under the GNU Lesser General Public
 * License version 3 (LGPL v3), with additional restrictions
 * prohibiting its use for training or improving artificial
 * intelligence and machine learning systems.
 *
 * Commercial use, modification, and redistribution are permitted,
 * subject to the terms and conditions of the license.
 *
 * This software is provided "AS IS", without warranty of any kind.
 *
 * See the LICENSE file at the root of this repository for
 * the complete license terms and conditions.
 */

module etabli.edit.ui.panel.main;

import std;
import etabli.context;
import etabli.directory_watcher;
import etabli.event_manager;
import etabli.edit.events;
import etabli.edit.ui.panel.filesystem;
import etabli.edit.ui.panel.source_tree;
import etabli.edit.ui.theme;
import etabli.native_window;
import etabli.edit.ui.widgets;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.event;
import etabli.ui.icon_svg;
import etabli.ui.tab_bar;

namespace etabli::edit {
    MainPanel::MainPanel(
        const Theme &theme,
        const Preferences &preferences,
        ui::TooltipManager &tooltips,
        std::filesystem::path root,
        std::set<std::filesystem::path> expandedDirectories,
        GitPanel::OpenFile openFile)
        : theme{theme},
          preferences{preferences},
          tooltips{tooltips},
          root{std::move(root)},
          expandedDirectories{std::move(expandedDirectories)},
          openFile{std::move(openFile)} {}

    MainPanel::~MainPanel() {
        if (timer) {
            timer->stop();
        }
    }

    void MainPanel::eventAttach() {
        TabContainer::eventAttach();
        setFontScale(theme.MAIN_PANEL_FONT_SCALE);
        setResources("");
        setTabBarHeight(theme.BAR_HEIGHT);
        subscribe(APPEARANCE_CHANGED, [this](const auto &event) {
            setTabBarHeight(event.payload.BAR_HEIGHT);
            setFontScale(event.payload.MAIN_PANEL_FONT_SCALE);
        });
        const Widgets widgets{theme};
        const auto bar = getTabBar();
        const auto expand = widgets.addIconButton(*bar, "expand-all.svg", ui::Alignment::RIGHTCENTER);
        const auto collapse = widgets.addIconButton(*bar, "collapse-all.svg", ui::Alignment::RIGHTCENTER);
        tooltips.add(expand, _T("hint_expand_all"), true);
        tooltips.add(collapse, _T("hint_collapse_all"), true);
        const auto filesIcon = widgets.createIcon("folder.svg");
        const auto symbolsIcon = widgets.createIcon("symbol-tree.svg");
        const auto gitIcon = widgets.createIcon("git-commit-horizontal.svg");
        files = std::make_shared<FileSystemPanel>(theme, tooltips);
        const auto symbols = std::make_shared<SourceTreePanel>(theme, preferences, tooltips);
        git = std::make_shared<GitPanel>(theme, tooltips, root, openFile);
        addTab(filesIcon, files);
        addTab(gitIcon, git);
        addTab(symbolsIcon, symbols);
        tooltips.add(filesIcon, _T("files_tab"), true);
        tooltips.add(symbolsIcon, _T("source_tree_title"), true);
        tooltips.add(gitIcon, _T("git_tab"), true);
        ignores = std::make_shared<IgnoreRules>(root);
        if (!root.empty()) {
            watcher = std::make_unique<DirectoryWatcher>(
                root,
                DirectoryWatcher::Options{
                    .ignoredPaths = ignores->getTreePatterns(),
                    .alwaysInclude = {".git/HEAD", ".git/index", ".git/logs/HEAD", ".gitignore", ".editignore"}});
        }
        files->setRoot(root, ignores, std::move(expandedDirectories));
        git->reload();
        const auto setExpanded = [this, symbols](const bool expanded) {
            const auto selected = getSelectedContent();
            if (selected == files) {
                files->setAllExpanded(expanded);
            } else if (selected == symbols) {
                ctx().events.push(SET_SOURCE_TREE_EXPANDED, expanded, symbols->id);
            }
        };
        subscribe(ui::UIEvent::OnClick, expand->id, [setExpanded](const auto &) { setExpanded(true); });
        subscribe(ui::UIEvent::OnClick, collapse->id, [setExpanded](const auto &) { setExpanded(false); });
        const auto updateTreeButtons = [this, symbols, expand, collapse] {
            const auto selected = getSelectedContent();
            const auto treeSelected = selected == files || selected == symbols;
            expand->setEnabled(treeSelected);
            collapse->setEnabled(treeSelected);
        };
        updateTreeButtons();
        subscribe(ui::UIEvent::OnSelectItem, id, [this, updateTreeButtons](const auto &) {
            updateTreeButtons();
            if (getSelectedContent() == git) {
                git->reload();
            }
        });
        pollChanges();
    }

    void MainPanel::onDetach() {
        if (timer) {
            timer->stop();
        }
    }

    std::set<std::filesystem::path> MainPanel::getExpandedDirectories() const {
        return files ? files->getExpandedDirectories() : expandedDirectories;
    }

    void MainPanel::pollChanges() {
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
                if (updatedRules->getTreePatterns() != ignores->getTreePatterns()) {
                    watcher->setIgnoredPaths(updatedRules->getTreePatterns());
                }
                if (rulesChanged) {
                    ignores = updatedRules;
                    files->setIgnorePatterns(ignores);

                } else {
                    files->refreshDirectories(directories);
                }
                git->reload();
                ctx().events.pushFrom(getNativeWindow().id, SOURCE_DISK_CHECK_REQUESTED);
                ctx().events.pushFrom(getNativeWindow().id, SOURCE_GIT_STATE_CHANGED, root);
            }
        }
        timer = ctx().timers.create(0.25f, [this] { pollChanges(); });
    }
}
