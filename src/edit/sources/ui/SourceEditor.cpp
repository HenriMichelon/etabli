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

module etabli.edit.sources.source_editor;

import std;
import etabli.edit.keymap;
import etabli.edit.local_history;
import etabli.edit.sources.debug_actions;
import etabli.edit.sources.source_editor_widget;
import etabli.event_manager;
import etabli.edit.sources.lsp_client;
import etabli.timer;
import etabli.timers;
import etabli.signal_manager;
import etabli.context;
import etabli.edit.events;
import etabli.edit.project_preferences;
import etabli.edit.sources.git_line_diff;
import etabli.edit.ui.theme;
import etabli.edit.ui.widgets;
import etabli.edit.sources.text_position;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.tooltip;
import etabli.edit.ui.dialog.search;
import etabli.json;
import etabli.locale;
import etabli.log;
import etabli.main_loop;
import etabli.native_window;
import etabli.ui.alignment;
import etabli.ui.event;
import etabli.ui.modal_dialog;
import etabli.ui.text;
import etabli.ui.text_input_dialog;
import etabli.ui.tree_view;
import etabli.window_event;

namespace etabli::edit {
    namespace {
        constexpr std::string_view UTF8_BOM{"\xef\xbb\xbf"};

        std::string readSource(const std::filesystem::path &path) {
            if (!std::filesystem::is_regular_file(path)) {
                throw std::runtime_error{_T("git_open_failed")};
            }
            std::ifstream input{path, std::ios::binary};
            if (!input) {
                throw std::runtime_error{_T("git_open_failed")};
            }
            std::string text{std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
            if (input.bad() || text.contains('\0')) {
                throw std::runtime_error{_T("git_open_failed")};
            }
            return text;
        }
    }

    SourceEditor::SourceEditor(
        const std::filesystem::path &path,
        ui::TooltipManager &tooltips,
        const Theme &theme,
        const std::filesystem::path &projectRoot)
        : Widget{WIDGET},
          path{path},
          projectRoot{projectRoot},
          tooltips{tooltips},
          theme{theme},
          editor{std::make_shared<TextEditor>(theme.GIT_MARKERS)},
          onDisk{readSource(path)} {
        const auto filename = path.filename().u8string();
        editor->setFileName({filename.begin(), filename.end()});
        editor->setText(onDisk.starts_with(UTF8_BOM) ? onDisk.substr(UTF8_BOM.size()) : onDisk);
        savedLines = editor->getLines();
        editor->setOnLanguageAction([this](auto action, auto position) { requestLanguageAction(action, position); });
    }

    bool SourceEditor::onShortcutKey(
        const Key &key,
        const ui::Widget &focusedWidget) {
        if (&focusedWidget == editor.get() && searchBar && searchBar->isVisible() &&
            Keymap::match(ShortcutContext::SOURCE_SEARCH, key) == ShortcutCommand::DISMISS) {
            searchBar->close();
            return true;
        }
        return false;
    }

    void SourceEditor::onAttach() {
        setPadding(0.0f);
        skipInvisibleChildren(true);
        searchBar = create<SearchBar>(ui::Alignment::TOP, *editor, tooltips);
        bool supportsRest{};
        ctx().signals.fire(QUERY_REST_SUPPORT, {getNativeWindow().id, supportsRest});
        if (supportsRest && path.extension() == ".http") {
            const Widgets widgets{theme};
            const auto toolbar = widgets.addPanelToolbar(*this);
            const auto run = widgets.addIconButton(*toolbar, "play.svg", ui::Alignment::LEFTCENTER);
            const auto runAll = widgets.addIconButton(*toolbar, "list-checks.svg", ui::Alignment::LEFTCENTER);
            tooltips.add(run, _T("rest_run_request"), false);
            tooltips.add(runAll, _T("rest_run_file"), false);
            subscribe(ui::UIEvent::OnClick, run->id, [this](const auto &) {
                ctx().events.pushFrom(
                    getNativeWindow().id,
                    RUN_REST_REQUEST,
                    {path, editor->getText(), editor->getCaret().line + 1});
            });
            subscribe(ui::UIEvent::OnClick, runAll->id, [this](const auto &) {
                ctx().events.pushFrom(getNativeWindow().id, RUN_REST_REQUEST, {path, editor->getText(), std::nullopt});
            });
        }
        add(editor, ui::Alignment::FILL);
        editor->setOnBreakpointToggle([this](std::size_t line) {
            ctx().events.pushFrom(getNativeWindow().id, TOGGLE_DEBUG_BREAKPOINT, {path.lexically_normal(), line});
        });
        subscribe(DEBUG_SOURCE_CHANGED, [this](const auto &event) {
            if (event.windowId == getNativeWindow().id) {
                refreshDebugMarkers();
            }
        });
        refreshDebugMarkers();
        subscribe(MainLoop::PROCESS, [this](const auto &) { updateLanguageServer(); });
        subscribe(SOURCE_GIT_STATE_CHANGED, [this](const auto &event) {
            if (!isVisible() || event.windowId != getNativeWindow().id) {
                return;
            }
            std::error_code error;
            const auto root = std::filesystem::weakly_canonical(event.payload, error);
            const auto relative = path.lexically_relative(root);
            if (!error && !relative.empty() && *relative.begin() != "..") {
                scheduleGitMarkers();
            }
        });
    }

    void SourceEditor::refreshDebugMarkers() const {
        DebugSourceMarkers markers;
        ctx().signals.fire(QUERY_DEBUG_SOURCE, {getNativeWindow().id, path, markers});
        editor->setDebugMarkers(std::move(markers));
    }

    void SourceEditor::onDetach() {
        editor->setOnBreakpointToggle({});
        cancelGitMarkers();
        if (const auto client = languageClient.lock()) {
            client->closeDocument(path);
        }
        languageClient.reset();
        requestedSymbolRevision.reset();
        documentSymbols.clear();
        editor->setOnDefinitionRequest({});
        searchBar.reset();
    }

    void SourceEditor::onShow() {
        scheduleGitMarkers();
        if (isAttached()) {
            publishDocumentSymbols();
        }
    }

    void SourceEditor::onHide() {
        cancelGitMarkers();
        if (isAttached()) {
            ctx().events.pushFrom(getNativeWindow().id, ACTIVE_SOURCE_SYMBOLS_CHANGED, {});
        }
    }

    void SourceEditor::publishDocumentSymbols() const {
        ctx().events.pushFrom(getNativeWindow().id, ACTIVE_SOURCE_SYMBOLS_CHANGED, {path, documentSymbols});
    }

    void SourceEditor::updateDocumentSymbols(const std::shared_ptr<LanguageClient> &client) {
        const auto revision = editor->getTextRevision();
        if (requestedSymbolRevision == revision ||
            std::chrono::steady_clock::now() - symbolsChangedAt < std::chrono::milliseconds{250}) {
            return;
        }
        requestedSymbolRevision = revision;
        client->requestDocumentSymbols(
            path,
            [weak = weak_from_this(), server = std::weak_ptr{client}, revision](const auto &symbols) {
                const auto source = std::static_pointer_cast<SourceEditor>(weak.lock());
                const auto client = server.lock();
                if (!source || !source->isAttached() || !client || !client->isRunning() ||
                    source->languageClient.lock() != client || source->editor->getTextRevision() != revision ||
                    source->documentSymbols == symbols) {
                    return;
                }
                source->documentSymbols = symbols;
                if (source->isVisible()) {
                    source->publishDocumentSymbols();
                }
            });
    }

    void SourceEditor::scheduleGitMarkers() {
        if (!isAttached() || !isVisible()) {
            return;
        }
        if (gitMarkersTimer) {
            gitMarkersTimer->stop();
        }
        gitMarkersTimer = ctx().timers.create(0.25f, [weak = weak_from_this(), generation = ++gitGeneration] {
            if (const auto source = std::static_pointer_cast<SourceEditor>(weak.lock());
                source && generation == source->gitGeneration && source->isVisible()) {
                source->gitMarkersTimer.reset();
                source->refreshGitMarkers(generation);
            }
        });
    }

    void SourceEditor::cancelGitMarkers() {
        ++gitGeneration;
        if (const auto timer = std::exchange(gitMarkersTimer, {})) {
            timer->stop();
        }
        gitMarkers.cancel();
    }

    void SourceEditor::refreshGitMarkers(const std::size_t generation) {
        gitMarkers.sourceChanges(
            path,
            editor->getText(),
            editor->getLineCount(),
            [weak = weak_from_this(), generation, revision = editor->getTextRevision()](
                std::vector<GitLineChange> markers) {
                if (const auto source = std::static_pointer_cast<SourceEditor>(weak.lock());
                    source && generation == source->gitGeneration && revision == source->editor->getTextRevision() &&
                    source->isVisible()) {
                    source->editor->setGitLineMarkers(std::move(markers));
                }
            });
    }

    void SourceEditor::find(const bool replace) {
        if (searchBar) {
            searchBar->open(replace);
        }
    }

    void SourceEditor::documentChanged() {
        symbolsChangedAt = std::chrono::steady_clock::now();
        editor->setModified(editor->getLines() != savedLines);
        diagnostics.clear();
        scheduleGitMarkers();
        if (searchBar) {
            searchBar->documentChanged();
        }
    }

    void SourceEditor::removeTooltips() { searchBar->removeTooltips(); }

    std::string SourceEditor::diskText(const std::string &text) const {
        std::string result;
        if (onDisk.starts_with(UTF8_BOM)) {
            result += UTF8_BOM;
        }
        const auto newline = onDisk.find('\n');
        if (newline != std::string::npos && newline > 0 && onDisk[newline - 1] == '\r') {
            for (const auto character : text) {
                if (character == '\n') {
                    result += '\r';
                }
                result += character;
            }
        } else {
            result += text;
        }
        return result;
    }

    SourceDiskState SourceEditor::readDiskState() const {
        std::error_code error;
        const auto status = std::filesystem::symlink_status(path, error);
        if (status.type() == std::filesystem::file_type::not_found &&
            (!error || error == std::errc::no_such_file_or_directory)) {
            const auto parent = std::filesystem::canonical(path.parent_path(), error);
            return {.missing = !error && parent == path.parent_path()};
        }
        if (error || !std::filesystem::is_regular_file(status) || std::filesystem::canonical(path, error) != path ||
            error) {
            return {};
        }
        try {
            return {.bytes = readSource(path)};
        } catch (const std::exception &) {
            return {};
        }
    }

    bool SourceEditor::matchesDisk(const SourceDiskState &state) const { return state.bytes && *state.bytes == onDisk; }

    bool SourceEditor::reloadFromDisk(const SourceDiskState &state) {
        if (!state.bytes || readDiskState() != state) {
            return false;
        }
        onDisk = *state.bytes;
        editor->setText(onDisk.starts_with(UTF8_BOM) ? onDisk.substr(UTF8_BOM.size()) : onDisk, true);
        savedLines = editor->getLines();
        documentChanged();
        editor->setDiagnostics({});
        synchronizeLanguageServer();
        return true;
    }

    void SourceEditor::writeFile(
        const std::string &text,
        const SourceDiskState &expected) {
        if ((!expected.bytes && !expected.missing) || readDiskState() != expected) {
            throw std::runtime_error{_T("source_error_changed")};
        }
        const auto directory = path.parent_path() / std::format(".edit-save-{}", std::random_device{}());
        if (!std::filesystem::create_directory(directory)) {
            throw std::runtime_error{_T("source_error_write")};
        }
        const auto temporary = directory / path.filename();
        const auto cleanup = [&] {
            std::error_code error;
            std::filesystem::remove(temporary, error);
            std::filesystem::remove(directory, error);
        };
        try {
            std::ofstream output{temporary, std::ios::binary};
            output << text;
            output.close();
            if (!output) {
                throw std::runtime_error{_T("source_error_write")};
            }
            if (expected.bytes) {
                std::filesystem::permissions(temporary, std::filesystem::status(path).permissions());
            }
            if (readDiskState() != expected) {
                throw std::runtime_error{_T("source_error_changed")};
            }
            if (expected.missing) {
                std::filesystem::create_hard_link(temporary, path);
            } else {
                std::filesystem::rename(temporary, path);
            }
        } catch (...) {
            cleanup();
            throw;
        }
        cleanup();
    }

    bool SourceEditor::save(const SourceDiskState &expected) {
        if (!editor->isModified()) {
            return true;
        }
        try {
            auto lines = editor->getLines();
            auto bytes = diskText(editor->getText());
            if (!expected.bytes || bytes != *expected.bytes) {
                writeFile(bytes, expected);
                if (expected.bytes) {
                    LocalHistory::record(projectRoot, path, LocalHistoryAction::MODIFIED, {}, *expected.bytes);
                }
            } else if (readDiskState() != expected) {
                throw std::runtime_error{_T("source_error_changed")};
            }
            onDisk = std::move(bytes);
            savedLines = std::move(lines);
            editor->setModified(false);
            scheduleGitMarkers();
            if (const auto client = languageClient.lock(); client && client->isRunning()) {
                synchronizeLanguageServer();
                client->saveDocument(path);
            }
            const auto &name = editor->getFileName();
            return true;
        } catch (const std::exception &error) {
            const auto &name = editor->getFileName();
            const auto reason = std::string_view{error.what()};
            ctx().events.push(
                LOG_MESSAGE,
                {LogLevel::ERROR, std::vformat(_T("source_error_save"), std::make_format_args(name, reason))});
            return false;
        }
    }

    void SourceEditor::connectLanguageServer(
        const std::shared_ptr<LanguageClient> &client,
        const std::filesystem::path &root) {
        if (!client || languageClient.lock() == client) {
            return;
        }
        if (const auto previous = languageClient.lock()) {
            previous->closeDocument(path);
        }
        workspaceRoot = root;
        languageClient = client;
        requestedSymbolRevision.reset();
        if (!documentSymbols.empty()) {
            documentSymbols.clear();
            if (isVisible()) {
                publishDocumentSymbols();
            }
        }
        diagnosticState.reset();
        client->openDocument(path, editor->getText());
        synchronizedRevision = editor->getTextRevision();
        editor->setOnCompletionRequest(
            [this](auto generation, auto position) { requestCompletion(generation, position); });
        editor->setOnHoverRequest([this](auto generation, auto position) { requestHover(generation, position); });
        editor->setOnDefinitionRequest(
            [this](auto generation, auto position) { requestDefinitionHover(generation, position); });
    }

    void SourceEditor::synchronizeLanguageServer() {
        if (const auto client = languageClient.lock();
            client && client->isRunning() && synchronizedRevision != editor->getTextRevision()) {
            client->updateDocument(path, editor->getText());
            synchronizedRevision = editor->getTextRevision();
        }
    }

    void SourceEditor::updateLanguageServer() {
        const auto client = languageClient.lock();
        if (!client || !client->isRunning()) {
            editor->setOnDefinitionRequest({});
            requestedSymbolRevision.reset();
            if (!documentSymbols.empty()) {
                documentSymbols.clear();
                if (isVisible()) {
                    publishDocumentSymbols();
                }
            }
            if (diagnosticState) {
                diagnosticState.reset();
                diagnostics.clear();
                editor->setDiagnostics({});
            }
            return;
        }
        synchronizeLanguageServer();
        if (!isVisible()) {
            return;
        }
        updateDocumentSymbols(client);
        const auto snapshot = client->diagnosticsState(path);
        if (diagnosticState == snapshot) {
            return;
        }
        diagnosticState = snapshot;
        diagnostics.clear();
        if (snapshot.running && snapshot.revision > 0) {
            for (auto item : client->getDiagnostics(path, editor->getText())) {
                if (item.endLine >= editor->getLineCount()) {
                    continue;
                }
                try {
                    item.column = LanguageClient::textOffset(editor->getLine(item.line), 0, item.column);
                    item.endColumn = LanguageClient::textOffset(editor->getLine(item.endLine), 0, item.endColumn);
                    diagnostics.push_back(std::move(item));
                } catch (const std::runtime_error &) {
                }
            }
        }
        editor->setDiagnostics(diagnostics);
    }

    std::size_t SourceEditor::utf16Column(const TextEditor::Position position) const {
        return LanguageClient::utf16Column(std::string_view{editor->getLine(position.line)}.substr(0, position.column));
    }

    void SourceEditor::requestCompletion(
        const std::size_t generation,
        const TextEditor::Position position) {
        const auto client = languageClient.lock();
        if (!client || !client->isRunning()) {
            editor->showCompletion(generation, {});
            return;
        }
        synchronizeLanguageServer();
        client->requestCompletion(
            path,
            position.line,
            utf16Column(position),
            [weak = weak_from_this(), generation](const auto &items) {
                if (const auto source = std::static_pointer_cast<SourceEditor>(weak.lock());
                    source && source->isVisible()) {
                    source->editor->showCompletion(generation, items);
                }
            });
    }

    void SourceEditor::requestHover(
        const std::size_t generation,
        const TextEditor::Position position) {
        std::string diagnostic;
        for (const auto &item : diagnostics) {
            if (position >= TextEditor::Position{item.line, item.column} &&
                position <= TextEditor::Position{item.endLine, item.endColumn}) {
                if (!diagnostic.empty()) {
                    diagnostic += "\n";
                }
                diagnostic += item.message;
            }
        }
        if (!diagnostic.empty()) {
            editor->showHover(generation, diagnostic);
        }
        if (const auto client = languageClient.lock(); client && client->isRunning()) {
            synchronizeLanguageServer();
            client->requestHover(
                path,
                position.line,
                utf16Column(position),
                [weak = weak_from_this(), generation, diagnostic = std::move(diagnostic)](const auto &documentation) {
                    if (const auto source = std::static_pointer_cast<SourceEditor>(weak.lock());
                        source && source->isVisible() && !documentation.empty()) {
                        source->editor->showHover(
                            generation,
                            diagnostic.empty() ? documentation : diagnostic + "\n\n" + documentation);
                    }
                });
        }
    }

    void SourceEditor::requestDefinitionHover(
        const std::size_t generation,
        const TextEditor::Position position) {
        const auto client = languageClient.lock();
        if (!client || !client->isRunning()) {
            return;
        }
        synchronizeLanguageServer();
        client->requestDefinition(
            path,
            position.line,
            utf16Column(position),
            [weak = weak_from_this(), server = std::weak_ptr{client}, generation, revision = editor->getTextRevision()](
                const auto &location) {
                const auto source = std::static_pointer_cast<SourceEditor>(weak.lock());
                const auto client = server.lock();
                if (location && !location->path.empty() && source && client && client->isRunning() &&
                    source->languageClient.lock() == client && source->editor->getTextRevision() == revision) {
                    source->editor->showDefinitionHover(generation);
                }
            });
    }

    void SourceEditor::requestLanguageAction(
        const LanguageAction action,
        const TextEditor::Position position) {
        const auto client = languageClient.lock();
        if (!client || !client->isRunning()) {
            if (action != LanguageAction::SIGNATURE) {
                ctx().events.push(LOG_MESSAGE, {LogLevel::WARNING, _T("source_lsp_unavailable")});
            }
            return;
        }
        synchronizeLanguageServer();
        const auto column = utf16Column(position);
        const auto getSource =
            [weak = weak_from_this(), version = editor->getTextRevision(), generation = ++actionGeneration] {
                auto source = std::static_pointer_cast<SourceEditor>(weak.lock());
                if (!source || !source->isAttached() || !source->isVisible() ||
                    source->editor->getTextRevision() != version || source->actionGeneration != generation) {
                    source.reset();
                }
                return source;
            };
        switch (action) {
        case LanguageAction::DEFINITION:
            client->requestDefinition(path, position.line, column, [getSource](const auto &location) {
                if (const auto source = getSource()) {
                    if (location && !location->path.empty()) {
                        ctx().events.pushFrom(source->getNativeWindow().id, NAVIGATE_SOURCE, *location);
                    } else {
                        ctx().events.push(LOG_MESSAGE, {LogLevel::INFO, _T("source_definition_missing")});
                    }
                }
            });
            break;
        case LanguageAction::REFERENCES: {
            auto symbol = editor->getSelectedText();
            if (symbol.empty()) {
                editor->selectWordAt(position);
                symbol = editor->getSelectedText();
            }
            const auto dialog = std::make_shared<SearchDialog>(
                Theme{},
                tooltips,
                SearchDialog::Kind::USAGES,
                symbol,
                SearchProjectPreferences{},
                [client = std::weak_ptr{client}, path = path, position, column, windowId = getNativeWindow().id](
                    auto,
                    const auto &query,
                    const auto &,
                    const auto &,
                    const auto &reply) {
                    const auto server = client.lock();
                    if (!server) {
                        reply({});
                        return;
                    }
                    server->requestReferences(
                        path,
                        position.line,
                        column,
                        [reply, query, windowId](const auto &locations) {
                            SearchDialog::Results results;
                            for (const auto &location : locations) {
                                if (location.path.empty()) {
                                    continue;
                                }
                                const auto path = location.path.generic_u8string();
                                results.push_back(
                                    {query,
                                     std::format(
                                         "{}:{}:{}",
                                         std::string{path.begin(), path.end()},
                                         location.line + 1,
                                         location.column + 1),
                                     [windowId, location] {
                                         ctx().events.pushFrom(windowId, NAVIGATE_SOURCE, location);
                                     }});
                            }
                            reply(results);
                        });
                });
            dialog->add(*this);
            dialog->show();
            break;
        }
        case LanguageAction::DOCUMENT_SYMBOLS:
            client->requestDocumentSymbols(path, [getSource](const auto &symbols) {
                if (const auto source = getSource()) {
                    std::vector<std::pair<std::string, SymbolLocation>> rows;
                    const auto append = [&](const auto &self, const auto &entries, const std::string &prefix) -> void {
                        for (const auto &symbol : entries) {
                            rows.emplace_back(
                                prefix + symbol.name,
                                SymbolLocation{source->path, symbol.line, symbol.column});
                            self(self, symbol.children, prefix + "  ");
                        }
                    };
                    append(append, symbols, "");
                    source->showLocations(_T("source_document_symbols"), rows);
                }
            });
            break;
        case LanguageAction::WORKSPACE_SYMBOLS:
            requestWorkspaceSymbols();
            break;
        case LanguageAction::SIGNATURE:
            client->requestSignatureHelp(path, position.line, column, [getSource, position](const auto &signature) {
                if (const auto source = getSource();
                    source && source->editor->getCaret() == position && !signature.label.empty()) {
                    source->editor->showSignature(
                        signature.label + (signature.documentation.empty() ? "" : "\n" + signature.documentation));
                }
            });
            break;
        case LanguageAction::FORMAT:
            if (!editor->isReadOnly()) {
                client->requestFormatting(
                    path,
                    editor->getTabSize(),
                    editor->isInsertSpaces(),
                    [getSource](const auto &edits) {
                        if (const auto source = getSource(); source && edits.isArray()) {
                            try {
                                const auto text = source->editor->getText();
                                const auto formatted = LanguageClient::applyTextEdits(text, edits);
                                if (formatted != text) {
                                    source->editor->replaceText(formatted);
                                }
                            } catch (const std::exception &error) {
                                ctx().events.push(LOG_MESSAGE, {LogLevel::ERROR, error.what()});
                            }
                        }
                    });
            }
            break;
        case LanguageAction::RENAME:
            requestRename(position);
            break;
        }
    }

    void SourceEditor::requestRename(const TextEditor::Position position) {
        const auto client = languageClient.lock();
        if (!client || !client->supportsRename() || editor->isReadOnly()) {
            ctx().events.push(LOG_MESSAGE, {LogLevel::INFO, _T("source_rename_unavailable")});
            return;
        }
        const auto revision = editor->getTextRevision();
        const auto dialog = std::make_shared<ui::TextInputDialog>(
            _T("source_rename"),
            std::vector<std::string>{_T("source_rename"), _T("dialog_cancel")},
            [weak = weak_from_this(), position, revision](const std::string &name) -> std::string {
                const auto source = std::static_pointer_cast<SourceEditor>(weak.lock());
                const auto client = source ? source->languageClient.lock() : nullptr;
                if (!source || !client || !client->supportsRename() || revision != source->editor->getTextRevision()) {
                    return _T("source_refactor_stale");
                }
                if (name.find_first_not_of(" \t\r\n") == std::string::npos) {
                    return _T("source_refactor_empty");
                }
                source->synchronizeLanguageServer();
                client->requestRename(
                    source->path,
                    position.line,
                    source->utf16Column(position),
                    name,
                    [weak, revision, versions = client->documentVersions()](const JsonValue &edit) {
                        const auto source = std::static_pointer_cast<SourceEditor>(weak.lock());
                        const auto client = source ? source->languageClient.lock() : nullptr;
                        if (!source || !client || !source->isAttached() ||
                            source->editor->getTextRevision() != revision) {
                            return;
                        }
                        if (!edit.isObject()) {
                            ctx().events.push(LOG_MESSAGE, {LogLevel::WARNING, _T("source_refactor_failed")});
                            return;
                        }
                        ctx().signals.fire(
                            APPLY_SOURCE_WORKSPACE_EDIT,
                            {source->getNativeWindow().id, source->workspaceRoot, client, versions, edit});
                    });
                return {};
            });
        auto symbol = editor->getSelectedText();
        if (symbol.empty() || symbol.contains('\n')) {
            editor->selectWordAt(position);
            symbol = editor->getSelectedText();
        }
        dialog->setText(symbol);
        dialog->add(*this);
        dialog->subscribe(ui::UIEvent::OnHide, dialog->id, [weak = std::weak_ptr{dialog}](const auto &) {
            if (const auto current = weak.lock(); current && !current->isVisible()) {
                current->close();
            }
        });
        dialog->show();
    }

    void SourceEditor::requestWorkspaceSymbols() {
        const auto dialog = std::make_shared<ui::TextInputDialog>(
            _T("source_workspace_symbols"),
            std::vector<std::string>{_T("source_search_find"), _T("dialog_cancel")},
            [weak = weak_from_this()](const std::string &query) -> std::string {
                const auto source = std::static_pointer_cast<SourceEditor>(weak.lock());
                const auto client = source ? source->languageClient.lock() : nullptr;
                if (!client || !client->isRunning()) {
                    return _T("source_lsp_unavailable");
                }
                client->requestWorkspaceSymbols(query, [weak](const auto &symbols) {
                    if (const auto current = std::static_pointer_cast<SourceEditor>(weak.lock());
                        current && current->isVisible()) {
                        std::vector<std::pair<std::string, SymbolLocation>> rows;
                        for (const auto &symbol : symbols) {
                            rows.emplace_back(
                                symbol.container.empty() ? symbol.name : symbol.container + "::" + symbol.name,
                                symbol.location);
                        }
                        current->showLocations(_T("source_workspace_symbols"), rows);
                    }
                });
                return {};
            });
        dialog->add(*this);
        dialog->subscribe(ui::UIEvent::OnHide, dialog->id, [weak = std::weak_ptr{dialog}](const auto &) {
            if (const auto current = weak.lock(); current && !current->isVisible()) {
                current->close();
            }
        });
        dialog->show();
    }

    void SourceEditor::showLocations(
        const std::string &title,
        const std::vector<std::pair<
            std::string,
            SymbolLocation>> &locations) {
        if (locations.empty()) {
            ctx().events.push(LOG_MESSAGE, {LogLevel::INFO, _T("source_no_locations")});
            return;
        }
        const auto dialog = std::make_shared<ui::ModalDialog>(
            title,
            std::vector<std::string>{_T("git_close")},
            850.0f,
            530.0f);
        dialog->add(*this);
        auto &box = dialog->getDialog();
        box.setCancelButton(0);
        const auto tree = box.getContent().create<ui::TreeView>(ui::Alignment::FILL);
        tree->updateItems([&] {
            for (const auto &[name, location] : locations) {
                tree->addItem(std::make_shared<ui::Text>(name))->setUserData(location);
            }
        });
        const auto windowId = getNativeWindow().id;
        dialog->subscribe(
            ui::UIEvent::OnDoubleClickItem,
            tree->id,
            [weak = std::weak_ptr{dialog}, windowId](const auto &event) {
                const auto item = std::dynamic_pointer_cast<ui::TreeView::Item>(event.payload.item);
                const auto location = item ? std::any_cast<SymbolLocation>(&item->getUserData()) : nullptr;
                if (const auto current = weak.lock(); current && location && !location->path.empty()) {
                    current->close();
                    ctx().events.pushFrom(windowId, NAVIGATE_SOURCE, *location);
                }
            });
        dialog->subscribe(ui::UIEvent::OnSelectItem, box.id, [weak = std::weak_ptr{dialog}](const auto &) {
            if (const auto current = weak.lock()) {
                current->close();
            }
        });
        dialog->show();
    }
}
