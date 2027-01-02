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

export module etabli.edit.window;

import std;
import etabli.context;
import etabli.edit.events;
import etabli.resources.font;
import etabli.edit.file_actions;
import etabli.edit.sources.lsp_client;
import etabli.edit.sources.lsp_servers;
import etabli.edit.sources.lsp_types;
import etabli.json;
import etabli.edit.sources.editors_tab_bar;
import etabli.edit.sources.image_editor;
import etabli.edit.sources.source_editor;
import etabli.edit.sources.source_editor_widget;
import etabli.edit.sources.text_position;
import etabli.edit.sources.text_search;
import etabli.edit.context;
import etabli.edit.cmake_project;
import etabli.edit.docker_project;
import etabli.edit.flutter_project;
import etabli.edit.golang_project;
import etabli.edit.main_tool_bar;
import etabli.edit.preferences;
import etabli.edit.project;
import etabli.edit.project_factory;
import etabli.event_manager;
import etabli.event_subscriptions;
import etabli.signal_manager;
import etabli.edit.ui.dialog.search;
import etabli.edit.project_preferences;
import etabli.edit.status_bar;
import etabli.edit.undo_manager;
import etabli.edit.ui.panel.bottom;
import etabli.edit.ui.panel.docked;
import etabli.edit.ui.panel.main;
import etabli.edit.ui.panel.rest;
import etabli.edit.ui.theme;
import etabli.geometry_2d;
import etabli.locale;
import etabli.log;
import etabli.main_loop;
import etabli.native_window;
import etabli.renderers.vector_2d;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.dialog_box;
import etabli.ui.event;
import etabli.ui.modal_dialog;
import etabli.ui.text;
import etabli.ui.dialog;

export namespace etabli::edit {
    class EditWindow {
    public:
        EditWindow(
            const NativeWindowConfiguration &configuration,
            std::function<void()> requestQuit)
            : theme{Theme::load()},
              window{configuration},
              context{
                  configureWindowStyle(
                      window,
                      theme),
                  std::move(requestQuit)},
              statusBar{
                  window,
                  theme},
              sidebar{std::make_shared<DockedPanel>(
                  Rect{
                      0.0f,
                      theme.BAR_HEIGHT,
                      DEFAULT_SIDEBAR_WIDTH,
                      DOCK_TOP - theme.BAR_HEIGHT},
                  theme,
                  std::string{},
                  ui::Window::RESIZEABLE_RIGHT)},
              bottomPanel{std::make_shared<BottomPanel>(
                  Rect{
                      DEFAULT_SIDEBAR_WIDTH,
                      theme.BAR_HEIGHT,
                      VECTOR_2D_SCREEN_SIZE - DEFAULT_SIDEBAR_WIDTH,
                      DEFAULT_BOTTOM_HEIGHT},
                  theme,
                  context.tooltipManager)},
              fileActions{*sidebar},
              undoManager{window.id},
              mainToolBar{
                  context,
                  theme,
                  preferences,
                  [this] { selectProject(); }} {
            context.languageServers.configure(preferences.getLanguageServerCommands());
            sidebar->setMinimumSize(160.0f, DOCK_TOP - theme.BAR_HEIGHT);
            sidebar->setMaximumSize(VECTOR_2D_SCREEN_SIZE - 160.0f, DOCK_TOP - theme.BAR_HEIGHT);
            bottomPanel->setMaximumSize(VECTOR_2D_SCREEN_SIZE, DOCK_TOP - theme.BAR_HEIGHT - theme.BAR_HEIGHT);
            window.addUiWindow(sidebar);
            window.addUiWindow(bottomPanel);
            sidebar->setOnResize([this](const DockedPanel &panel) {
                auto rect = bottomPanel->getRect();
                rect.x = panel.getRect().x + panel.getWidth();
                rect.width = VECTOR_2D_SCREEN_SIZE - rect.x;
                bottomPanel->setRect(rect);
            });
            bottomPanel->setOnResize([this](const DockedPanel &) { resizeSourceArea(); });
            const auto dimensions = preferences.getDockedPanelDimensions(
                {DEFAULT_SIDEBAR_WIDTH, DEFAULT_BOTTOM_HEIGHT});
            sidebar->setWidth(dimensions.sidebarWidth);
            bottomPanel->setHeight(dimensions.bottomHeight);
            sidebar->setOnResizeFinished(
                [this](const DockedPanel &panel) { preferences.setSidebarWidth(panel.getWidth()); });
            bottomPanel->setOnResizeFinished(
                [this](const DockedPanel &panel) { preferences.setBottomPanelHeight(panel.getHeight()); });
            bottomPanel->show();
            sourceArea = std::make_shared<ui::Window>(sourceAreaRect());
            window.addUiWindow(sourceArea);
            sourceTabs = sourceArea->create<EditorsTabBar>(ui::Alignment::FILL, context, theme);
            subscriptions.subscribe(APPEARANCE_CHANGED, [this](const auto &event) {
                theme = event.payload;
                configureWindowStyle(window, theme);
                const auto dockHeight = DOCK_TOP - theme.BAR_HEIGHT;
                sidebar->setMinimumSize(160.0f, dockHeight);
                sidebar->setMaximumSize(VECTOR_2D_SCREEN_SIZE - 160.0f, dockHeight);
                auto sidebarRect = sidebar->getRect();
                sidebarRect.y = theme.BAR_HEIGHT;
                sidebarRect.height = dockHeight;
                sidebar->setRect(sidebarRect);
                bottomPanel->setMaximumSize(VECTOR_2D_SCREEN_SIZE, dockHeight - theme.BAR_HEIGHT);
                auto bottomRect = bottomPanel->getRect();
                bottomRect.y = theme.BAR_HEIGHT;
                bottomPanel->setRect(bottomRect);
                resizeSourceArea();
            });
            subscriptions.subscribe(QUERY_PROJECT_DIRECTORY, [this](const auto &signal) {
                if (signal.payload.windowId == window.id && project) {
                    signal.payload.directory = project->getDirectory();
                }
            });
            subscriptions.subscribe(QUERY_REST_SUPPORT, [this](const auto &signal) {
                if (signal.payload.windowId == window.id && project) {
                    signal.payload.supported = project->supportsRest();
                }
            });
            subscriptions.subscribe(RUN_REST_REQUEST, [this](const auto &event) {
                if (event.windowId == window.id && restPanel) {
                    bottomPanel->showProjectTab(restPanel);
                    restPanel->run(event.payload);
                }
            });
            subscriptions.subscribe(OPEN_PROJECT, [this](const auto &event) {
                if (event.windowId == window.id) {
                    openProject(event.payload);
                }
            });
            subscriptions.subscribe(OPEN_SOURCE_FILE, [this](const auto &event) {
                if (event.windowId == window.id) {
                    navigateToSource(event.payload, 0);
                }
            });

            subscriptions.subscribe(OPEN_GIT_DIFF, [this](const auto &event) {
                if (event.windowId == window.id) {
                    sourceArea->show();
                    sourceTabs->openDiff(event.payload);
                }
            });

            subscriptions.subscribe(OPEN_LOCAL_HISTORY, [this](const auto &event) {
                if (event.windowId == window.id && project) {
                    sourceArea->show();
                    sourceTabs->openHistory(project->getDirectory(), event.payload, [this](const auto &path) {
                        openSource(path, 0);
                    });
                }
            });

            subscriptions.subscribe(LANGUAGE_SERVER_INSTALLED, [this](const auto &event) {
                if (event.windowId == window.id) {
                    const auto &[root, path] = event.payload;
                    if (const auto source = sourceTabs->findEditor(path)) {
                        connectLanguageServer(path, source, root);
                    }
                }
            });

            subscriptions.subscribe(NAVIGATE_SOURCE, [this](const auto &event) {
                if (event.windowId == window.id) {
                    const auto &location = event.payload;
                    navigateToSource(location.path, location.line + 1, location.column);
                }
            });
            subscriptions.subscribe(RESTORE_SOURCE_POSITION, [this](const auto &signal) {
                const auto &request = signal.payload;
                if (request.windowId == window.id) {
                    request.restored = restoreSourcePosition(request.point);
                }
            });
            subscriptions.subscribe(APPLY_SOURCE_WORKSPACE_EDIT, [this](const auto &event) {
                if (event.payload.windowId == window.id) {
                    applySourceWorkspaceEdit(event.payload);
                }
            });

            const auto sourceAction = [this](const auto &action, auto callback) {
                subscriptions.subscribe(action, [this, callback](const auto &event) {
                    if (event.windowId == window.id) {
                        callback();
                    }
                });
            };
            sourceAction(SEARCH_TEXT, [this] { openSearch(SearchDialog::Kind::TEXT); });
            sourceAction(SEARCH_SYMBOLS, [this] { openSearch(SearchDialog::Kind::SYMBOLS); });
            sourceAction(SEARCH_FILES, [this] { openSearch(SearchDialog::Kind::FILES); });
            subscriptions.subscribe(SEARCH_DIRECTORY, [this](const auto &event) {
                if (event.windowId == window.id) {
                    openSearch(SearchDialog::Kind::TEXT, event.payload);
                }
            });
            sourceAction(SAVE_SOURCE, [this] { sourceTabs->saveActive(); });
            subscriptions.subscribe(QUERY_ACTIVE_SOURCE, [this](const auto &signal) {
                const auto &query = signal.payload;
                if (query.windowId == window.id) {
                    if (const auto source = sourceTabs->getActiveEditor()) {
                        const auto caret = source->getTextEditor()->getCaret();
                        query.location = SymbolLocation{source->getPath(), caret.line, caret.column};
                    }
                }
            });
            subscriptions.subscribe(SAVE_MODIFIED_SOURCES, [this](const auto &event) {
                if (event.payload.windowId == window.id) {
                    event.payload.saved = sourceTabs->saveAllModified();
                }
            });
            sourceAction(FIND_SOURCE, [this] { sourceTabs->findActive(false); });
            sourceAction(REPLACE_SOURCE, [this] { sourceTabs->findActive(true); });
            sourceAction(CLOSE_ACTIVE_SOURCE, [this] { sourceTabs->closeActive(); });

            subscriptions.subscribe(MainLoop::QUIT, [this](const auto &) {
                saveProjectPreferences();
                window.close();
            });

            std::error_code error;
            const auto lastProject = std::filesystem::canonical(preferences.getLastProject(), error);
            if (!error && std::filesystem::is_directory(lastProject, error)) {
                showProject(lastProject);
            } else {
                showProject(std::filesystem::current_path(error));
                selectProject();
            }
        }

        NativeWindow &getNativeWindow() { return window; }

    private:
        static constexpr float DOCK_TOP{VECTOR_2D_SCREEN_SIZE - Theme::MAIN_TOOLBAR_HEIGHT};
        static constexpr float DEFAULT_SIDEBAR_WIDTH{280.0f};
        static constexpr float DEFAULT_BOTTOM_HEIGHT{210.0f};

        Theme theme;
        NativeWindow window;
        Context context;
        StatusBar statusBar;
        Preferences preferences;
        std::shared_ptr<DockedPanel> sidebar;
        std::shared_ptr<BottomPanel> bottomPanel;
        std::shared_ptr<RestPanel> restPanel;
        std::shared_ptr<Project> project;
        std::weak_ptr<SearchDialog> searchDialog;
        std::shared_ptr<MainPanel> mainPanel;
        FileActions fileActions;
        UndoManager undoManager;
        MainToolBar mainToolBar;
        std::shared_ptr<ui::Window> sourceArea;
        std::shared_ptr<EditorsTabBar> sourceTabs;
        EventSubscriptions subscriptions;

        static NativeWindow &configureWindowStyle(
            NativeWindow &window,
            const Theme &theme) {
            window.setUiDefaultStyle(Theme::loadUiStyle());
            window.setUiDefaultFontScale(theme.INTERFACE_FONT_SCALE);
            window.setUiDefaultFontSdfThreshold(theme.INTERFACE_SDF_THRESHOLD.value_or(FontParams{}.threshold));
            window.setUiDefaultFontSdfEdgeWidth(theme.SDF_EDGE_WIDTH);
            return window;
        }

        Rect sourceAreaRect() const {
            const auto x = sidebar->getRect().x + sidebar->getWidth();
            const auto y = bottomPanel->getRect().y + bottomPanel->getHeight();
            return {x, y, VECTOR_2D_SCREEN_SIZE - x, DOCK_TOP - y};
        }

        void resizeSourceArea() {
            if (sourceArea) {
                sourceArea->setRect(sourceAreaRect());
            }
        }

        void saveProjectPreferences() {
            if (!project || !mainPanel) {
                return;
            }
            OpenTabsProjectPreferences tabs;
            for (const auto &path : sourceTabs->getOpenSources()) {
                auto relative = path.lexically_relative(project->getDirectory());
                if (!relative.empty() && relative != "." && *relative.begin() != "..") {
                    tabs.sources.push_back(std::move(relative));
                }
            }
            auto &projectPreferences = project->getPreferences();
            projectPreferences.saveOpenTabs(tabs);
            projectPreferences.saveExpandedDirectories(mainPanel->getExpandedDirectories());
            projectPreferences.save();
        }

        void openSearch(
            SearchDialog::Kind kind,
            const std::filesystem::path &directory = {}) {
            if (!project || project->getDirectory().empty()) {
                return;
            }
            if (const auto existing = window.findUiWindow("search_dialog")) {
                if (const auto dialog = searchDialog.lock(); dialog == existing) {
                    dialog->selectTab(kind);
                }
                return;
            }
            const auto options = project->getPreferences().getSearchPreferences();
            auto query = options.history.empty() ? std::string{} : options.history.front();
            if (const auto source = sourceTabs->getActiveEditor(); source && source->getTextEditor()->hasSelection()) {
                const auto selection = source->getTextEditor()->getSelectedText();
                if (selection.find_first_of("\r\n") == std::string::npos) {
                    query = selection;
                }
            }
            const auto directoryText = directory.generic_u8string();
            const auto dialog = std::make_shared<SearchDialog>(
                theme,
                context.tooltipManager,
                kind,
                query,
                options,
                [this, directory](
                    auto tab,
                    const auto &text,
                    const auto &preferences,
                    const auto &replacement,
                    const auto &reply) {
                    if (tab == SearchDialog::Kind::SYMBOLS) {
                        searchSymbols(text, preferences, reply);
                    } else if (const auto active = searchDialog.lock()) {
                        project->search(
                            tab,
                            text,
                            preferences,
                            tab == SearchDialog::Kind::TEXT ? directory : std::filesystem::path{},
                            window.id,
                            active->getSearchToken(),
                            tab == SearchDialog::Kind::TEXT ? sourceTabs->snapshotSources()
                                                            : std::map<std::filesystem::path, TextSearchDocument>{},
                            replacement,
                            reply);
                    }
                },
                [current = std::weak_ptr{project}](const auto &text, const auto &preferences) {
                    if (const auto owner = current.lock()) {
                        owner->getPreferences().saveSearchPreferences(text, preferences);
                    }
                },
                std::string{directoryText.begin(), directoryText.end()},
                [this](const std::vector<TextSearchOccurrence> &selected) { return applySearchReplacement(selected); });
            searchDialog = dialog;
            dialog->add(*sourceArea);
            dialog->show();
        }

        std::string applySearchReplacement(const std::vector<TextSearchOccurrence> &selected) {
            struct PendingReplacement {
                std::shared_ptr<const TextSearchDocument> document;
                std::shared_ptr<SourceEditor> source;
                std::vector<const TextMatch *> matches;
                std::string text;
                bool newSource{};
            };

            std::map<std::filesystem::path, PendingReplacement> pending;
            for (const auto &occurrence : selected) {
                auto &file = pending[occurrence.document->path];
                file.document = occurrence.document;
                file.matches.push_back(&occurrence.match);
            }

            try {
                for (auto &[path, file] : pending) {
                    const auto &snapshot = *file.document;
                    std::error_code error;
                    if (std::filesystem::canonical(path, error) != path || error || ImageEditor::supports(path)) {
                        return _T("search_replace_stale");
                    }
                    file.source = sourceTabs->findEditor(path);
                    file.newSource = !file.source;
                    if (file.newSource) {
                        if (snapshot.revision || sourceTabs->hasTab(path)) {
                            return _T("search_replace_stale");
                        }
                        file.source = std::make_shared<SourceEditor>(
                            path,
                            context.tooltipManager,
                            theme,
                            project->getDirectory());
                    }

                    const auto &editor = file.source->getTextEditor();
                    const auto disk = file.source->readDiskState();
                    if (editor->isReadOnly() || !disk.bytes || disk.bytes != snapshot.disk ||
                        editor->getText() != snapshot.text ||
                        (snapshot.revision && editor->getTextRevision() != *snapshot.revision)) {
                        return _T("search_replace_stale");
                    }

                    std::size_t offset = 0;
                    for (const auto *match : file.matches) {
                        file.text.append(snapshot.text, offset, match->offset - offset);
                        file.text += match->replacement;
                        offset = match->offset + match->length;
                    }
                    file.text.append(snapshot.text, offset);
                }
            } catch (const std::exception &) {
                return _T("search_replace_stale");
            }

            std::size_t changed = 0;
            for (const auto &[path, file] : pending) {
                if (file.text == file.document->text) {
                    continue;
                }
                if (file.newSource) {
                    sourceTabs->addEditor(path, file.source);
                    connectLanguageServer(path, file.source, project->getDirectory());
                }
                file.source->getTextEditor()->replaceText(file.text);
                ++changed;
            }
            const auto count = selected.size();
            ctx().events.push(
                LOG_MESSAGE,
                {LogLevel::INFO, std::vformat(_T("search_replace_applied"), std::make_format_args(count, changed))});
            return {};
        }

        void searchSymbols(
            const std::string &query,
            const SearchProjectPreferences &options,
            const SearchDialog::Reply &reply) {
            auto symbols = std::make_shared<std::vector<WorkspaceSymbol>>();
            for (const auto &path : sourceTabs->getOpenSources()) {
                if (const auto source = sourceTabs->findEditor(path)) {
                    const auto append = [&](const auto &self, const auto &entries, const std::string &parent) -> void {
                        for (const auto &entry : entries) {
                            symbols->push_back({entry.name, parent, entry.kind, {path, entry.line, entry.column}});
                            self(self, entry.children, entry.name);
                        }
                    };
                    append(append, source->getDocumentSymbols(), {});
                }
            }
            reply(project->symbolResults(*symbols, query, options, window.id));
            if (!options.searchApp && !options.searchUser) {
                return;
            }
            const auto dialog = searchDialog.lock();
            if (!dialog) {
                return;
            }
            for (const auto &client : context.languageServers.getWorkspaceClients(project->getDirectory())) {
                client->requestWorkspaceSymbols(
                    query,
                    [owner = std::weak_ptr{project},
                     symbols,
                     query,
                     options,
                     reply,
                     windowId = window.id,
                     stop = dialog->getSearchToken()](const auto &found) {
                        if (const auto current = owner.lock(); current && !stop.stop_requested() && !found.empty()) {
                            symbols->insert(symbols->end(), found.begin(), found.end());
                            reply(current->symbolResults(*symbols, query, options, windowId));
                        }
                    });
            }
        }

        void showProject(const std::filesystem::path &directory) {
            sourceTabs->clearNavigation();
            if (const auto dialog = searchDialog.lock()) {
                dialog->close();
                searchDialog.reset();
            }
            bottomPanel->clearProjectTabs();
            restPanel.reset();
            project = ProjectFactory::create(directory);
            if (project->supportsRest()) {
                restPanel = std::make_shared<RestPanel>(theme, context.tooltipManager, project->getDirectory());
                bottomPanel->addProjectTab(restPanel, "bolt.svg", _T("rest_tab"));
            }
            fileActions.setProjectRoot(directory);
            for (const auto &instance : project->getProjects()) {
                if (const auto cmake = std::get_if<std::shared_ptr<CMakeProject>>(&instance)) {
                    (*cmake)->attachBottomTabs(*bottomPanel, context, theme, project->getProjectLabel(instance));
                } else if (const auto docker = std::get_if<std::shared_ptr<DockerProject>>(&instance)) {
                    (*docker)->attachBottomTabs(*bottomPanel, context, theme, project->getProjectLabel(instance));
                } else if (const auto go = std::get_if<std::shared_ptr<GoProject>>(&instance)) {
                    (*go)->attachBottomTabs(
                        *bottomPanel,
                        context,
                        theme,
                        project->getPreferences(),
                        project->getProjectLabel(instance));
                } else if (const auto flutter = std::get_if<std::shared_ptr<FlutterProject>>(&instance)) {
                    (*flutter)->attachBottomTabs(
                        *bottomPanel,
                        context,
                        theme,
                        project->getPreferences(),
                        project->getProjectLabel(instance));
                }
            }
            mainToolBar.setProject(project);
            mainPanel = std::make_shared<MainPanel>(
                theme,
                preferences,
                context.tooltipManager,
                project->getDirectory(),
                project->getPreferences().getExpandedDirectories(),
                [this](const std::filesystem::path &file, std::size_t line) { navigateToSource(file, line); });
            sidebar->setContent(mainPanel);
            sidebar->show();

            for (const auto &path : project->getPreferences().getOpenTabs().sources) {
                const auto file = directory / path;
                std::error_code error;
                const auto resolved = std::filesystem::canonical(file, error);
                if (error || !std::filesystem::is_regular_file(resolved, error)) {
                    continue;
                }
                const auto relative = resolved.lexically_relative(directory);
                if (!relative.empty() && *relative.begin() != "..") {
                    openSource(resolved, 0, {}, false);
                }
            }
        }

        void navigateToSource(
            const std::filesystem::path &file,
            const std::size_t line,
            const std::optional<std::size_t> utf16Column = {}) {
            const auto from = sourceTabs->getNavigationPoint();
            if (const auto source = openSource(file, line, utf16Column)) {
                sourceTabs->recordNavigation(from, {source->getPath(), source->getTextEditor()->getCaret()});
            }
        }

        bool restoreSourcePosition(const SourceNavigationPoint &point) {
            auto source = sourceTabs->findEditor(point.path);
            if (source) {
                sourceArea->show();
                sourceTabs->focusEditor(point.path);
            } else {
                std::error_code error;
                if (std::filesystem::canonical(point.path, error) != point.path || error) {
                    return false;
                }
                source = openSource(point.path, 0, {}, false);
                if (!source) {
                    return false;
                }
            }
            source->getTextEditor()->restorePosition(point.position);
            return true;
        }

        std::shared_ptr<SourceEditor> openSource(
            const std::filesystem::path &file,
            const std::size_t line,
            const std::optional<std::size_t> utf16Column = {},
            const bool reportError = true) {
            std::error_code error;
            const auto path = std::filesystem::canonical(file, error);
            if (error) {
                if (reportError) {
                    showOpenSourceError(file);
                }
                return {};
            }
            try {
                if (!sourceTabs->hasTab(path)) {
                    if (ImageEditor::supports(path)) {
                        sourceTabs->addImage(path, std::make_shared<ImageEditor>(path));
                    } else {
                        sourceTabs->addEditor(
                            path,
                            std::make_shared<SourceEditor>(
                                path,
                                context.tooltipManager,
                                theme,
                                project ? project->getDirectory() : std::filesystem::path{}));
                    }
                }
            } catch (const std::exception &) {
                if (reportError) {
                    showOpenSourceError(file);
                }
                return {};
            }
            const auto source = sourceTabs->findEditor(path);
            if (!source) {
                sourceArea->show();
                sourceTabs->focusEditor(path);
                return {};
            }
            const auto root = project && !project->getDirectory().empty() ? project->getDirectory()
                                                                          : path.parent_path();
            connectLanguageServer(path, source, root);
            sourceArea->show();
            sourceTabs->focusEditor(path);
            if (line > 0) {
                source->getTextEditor()->goToLine(line, utf16Column);
            }
            return source;
        }

        void connectLanguageServer(
            const std::filesystem::path &path,
            const std::shared_ptr<SourceEditor> &source,
            const std::filesystem::path &workspace) {
            try {
                source->connectLanguageServer(context.languageServers.forFile(workspace, path, window.id), workspace);
            } catch (const std::exception &error) {
                ctx().events.push(LOG_MESSAGE, {LogLevel::ERROR, error.what()});
            }
        }

        void applySourceWorkspaceEdit(const SourceWorkspaceEdit &request) {
            struct PendingEdit {
                std::filesystem::path path;
                std::shared_ptr<SourceEditor> source;
                std::string text;
                bool newSource;
            };

            try {
                if (!request.client->isRunning()) {
                    throw std::runtime_error{_T("source_refactor_stale")};
                }
                std::vector<PendingEdit> pending;
                std::set<std::filesystem::path> paths;
                const auto stage = [&](const std::string &uri, const JsonValue &version, const JsonValue &edits) {
                    if (!uri.starts_with("file://")) {
                        throw std::runtime_error{_T("source_refactor_unsupported")};
                    }
                    const auto path = std::filesystem::canonical(LanguageClient::uriToPath(uri));
                    const auto relative = path.lexically_relative(request.root);
                    if (relative.empty() || *relative.begin() == ".." || !paths.insert(path).second ||
                        ImageEditor::supports(path)) {
                        throw std::runtime_error{_T("source_refactor_unsupported")};
                    }
                    auto source = sourceTabs->findEditor(path);
                    if (source) {
                        source->synchronizeLanguageServer();
                    }
                    const auto previous = request.versions.find(LanguageClient::pathToURI(path));
                    const auto expected = previous == request.versions.end() ? -1 : previous->second;
                    const auto actual = request.client->documentVersion(path);
                    if (actual != expected ||
                        (version.isValid() && !version.isNull() &&
                         (!version.isNumber() || actual < 0 || version.getInteger(-1) != actual))) {
                        throw std::runtime_error{_T("source_refactor_stale")};
                    }
                    const auto newSource = !source;
                    if (newSource) {
                        source = std::make_shared<SourceEditor>(
                            path,
                            context.tooltipManager,
                            theme,
                            project ? project->getDirectory() : std::filesystem::path{});
                    }
                    const auto &editor = source->getTextEditor();
                    if (editor->isReadOnly() || (expected < 0 && editor->isModified())) {
                        throw std::runtime_error{_T("source_refactor_stale")};
                    }
                    const auto before = editor->getText();
                    auto after = LanguageClient::applyTextEdits(before, edits);
                    if (before != after) {
                        pending.push_back({path, std::move(source), std::move(after), newSource});
                    }
                };

                const auto documentChanges = request.edit["documentChanges"];
                const auto changes = request.edit["changes"];
                if (documentChanges.isArray()) {
                    for (const auto &entry : documentChanges.getValues()) {
                        const auto document = entry["textDocument"];
                        stage(document.getString("uri", ""), document["version"], entry["edits"]);
                    }
                } else if (changes.isObject()) {
                    for (const auto &uri : changes.getKeys()) {
                        stage(uri, {}, changes[uri]);
                    }
                } else {
                    throw std::runtime_error{_T("source_refactor_unsupported")};
                }

                for (const auto &edit : pending) {
                    if (edit.newSource) {
                        sourceTabs->addEditor(edit.path, edit.source);
                        edit.source->connectLanguageServer(request.client, request.root);
                    }
                    edit.source->getTextEditor()->replaceText(edit.text);
                }
                const auto count = pending.size();
                ctx().events.push(
                    LOG_MESSAGE,
                    {LogLevel::INFO, std::vformat(_T("source_refactor_applied"), std::make_format_args(count))});
            } catch (const std::exception &error) {
                const auto reason = std::string_view{error.what()};
                ctx().events.push(
                    LOG_MESSAGE,
                    {LogLevel::ERROR, std::vformat(_T("source_refactor_error"), std::make_format_args(reason))});
            }
        }

        void showOpenSourceError(const std::filesystem::path &file) {
            const auto filename = file.filename().u8string();
            const auto dialog = std::make_shared<ui::ModalDialog>(
                std::string{filename.begin(), filename.end()},
                std::vector<std::string>{_T("git_close")},
                800.0f,
                180.0f);
            dialog->add(*sidebar);
            auto &box = dialog->getDialog();
            box.setCancelButton(0);
            box.getContent().create<ui::Text>(ui::Alignment::FILL, _T("git_open_failed"));
            dialog->subscribe(ui::UIEvent::OnSelectItem, box.id, [weak = std::weak_ptr{dialog}](const auto &) {
                if (const auto current = weak.lock()) {
                    current->close();
                }
            });
            dialog->show();
        }

        void selectProject() {
#ifdef _WIN32
            const auto home = std::getenv("USERPROFILE");
#else
            const auto home = std::getenv("HOME");
#endif
            const auto location = home ? std::filesystem::path{home}.u8string() : std::u8string{};
            ui::OpenFileDialog::openDirectory(
                *sidebar,
                {
                    .selectLabel = _T("file_chooser_open"),
                    .cancelLabel = _T("file_chooser_cancel"),
                    .viewPreferences = Preferences{}.getFileChooserStore(),
                },
                [this](const std::string &path) {
                    if (path.empty()) {
                        return;
                    }
                    openProject(std::filesystem::path{std::u8string{path.begin(), path.end()}});
                },
                {location.begin(), location.end()},
                _T("open_project"));
        }

        void openProject(const std::filesystem::path &path) {
            std::error_code error;
            const auto directory = std::filesystem::canonical(path, error);
            if (error || !std::filesystem::is_directory(directory, error)) {
                return;
            }
            if (project && directory == project->getDirectory()) {
                preferences.setLastProject(directory);
                return;
            }
            sourceTabs->confirmCloseAll([this, directory] {
                saveProjectPreferences();
                sourceTabs->closeAll();
                showProject(directory);
                preferences.setLastProject(directory);
            });
        }
    };
}
