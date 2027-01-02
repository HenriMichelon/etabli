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

export module etabli.edit.sources.source_editor;

import etabli.window_event;
import std;
import etabli.edit.git_helper;
import etabli.edit.ui.theme;
import etabli.timer;
import etabli.edit.sources.lsp_client;
import etabli.edit.sources.lsp_types;
import etabli.edit.sources.search_bar;
import etabli.edit.sources.source_editor_widget;
import etabli.ui.core;
import etabli.ui.tooltip;

export namespace etabli::edit {
    struct SourceDiskState {
        std::optional<std::string> bytes;
        bool missing{};

        bool operator==(const SourceDiskState &) const = default;
    };

    class SourceEditor : public ui::Widget {
    public:
        SourceEditor(
            const std::filesystem::path &path,
            ui::TooltipManager &tooltips,
            const Theme &theme,
            const std::filesystem::path &projectRoot = {});

        void onAttach() override;
        void onDetach() override;
        void onShow() override;
        void onHide() override;
        bool onShortcutKey(
            const Key &key,
            const ui::Widget &focusedWidget) override;
        const std::filesystem::path &getPath() const { return path; }
        const auto &getTextEditor() const { return editor; }
        const auto &getDocumentSymbols() const { return documentSymbols; }
        void find(bool replace);
        void connectLanguageServer(
            const std::shared_ptr<LanguageClient> &client,
            const std::filesystem::path &root);
        void synchronizeLanguageServer();
        void documentChanged();
        void removeTooltips();
        SourceDiskState readDiskState() const;
        bool matchesDisk(const SourceDiskState &state) const;
        bool reloadFromDisk(const SourceDiskState &state);
        bool save(const SourceDiskState &expected);

    private:
        std::filesystem::path path;
        std::filesystem::path projectRoot;
        ui::TooltipManager &tooltips;
        const Theme &theme;
        std::shared_ptr<TextEditor> editor;
        std::shared_ptr<SearchBar> searchBar;
        std::string onDisk;
        std::vector<std::string> savedLines;
        std::filesystem::path workspaceRoot;
        std::weak_ptr<LanguageClient> languageClient;
        std::optional<LanguageClient::DiagnosticsState> diagnosticState;
        std::vector<Diagnostic> diagnostics;
        std::size_t synchronizedRevision{0};
        std::size_t actionGeneration{0};
        GitHelper gitMarkers;
        std::shared_ptr<Timer> gitMarkersTimer;
        std::size_t gitGeneration{0};

        std::vector<DocumentSymbol> documentSymbols;
        std::optional<std::size_t> requestedSymbolRevision;
        std::chrono::steady_clock::time_point symbolsChangedAt{};

        void refreshDebugMarkers() const;
        void publishDocumentSymbols() const;
        void updateDocumentSymbols(const std::shared_ptr<LanguageClient> &client);

        void scheduleGitMarkers();
        void cancelGitMarkers();
        void refreshGitMarkers(std::size_t generation);

        void updateLanguageServer();
        void requestCompletion(
            std::size_t generation,
            TextEditor::Position position);
        void requestHover(
            std::size_t generation,
            TextEditor::Position position);
        void requestDefinitionHover(
            std::size_t generation,
            TextEditor::Position position);
        void requestLanguageAction(
            LanguageAction action,
            TextEditor::Position position);
        void requestRename(TextEditor::Position position);
        void requestWorkspaceSymbols();
        void showLocations(
            const std::string &title,
            const std::vector<std::pair<
                std::string,
                SymbolLocation>> &locations);
        std::size_t utf16Column(TextEditor::Position position) const;

        std::string diskText(const std::string &text) const;
        void writeFile(
            const std::string &text,
            const SourceDiskState &expected);
    };
}
