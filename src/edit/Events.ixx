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

export module etabli.edit.events;

import std;
import etabli.edit.preferences;
import etabli.edit.ui.theme;
import etabli.edit.sources.lsp_client;
import etabli.edit.sources.lsp_types;
import etabli.json;
import etabli.geometry_2d;
import etabli.signal_manager;
import etabli.types;
import etabli.edit.sources.text_position;
import etabli.event_manager;
import etabli.log;

export namespace etabli::edit {
    struct LogMessage {
        LogLevel level;
        std::string text;
        std::string line{Log::formatPrefix(level) + text};
    };

    struct LanguageServerInstalled {
        std::filesystem::path root;
        std::filesystem::path path;
    };

    struct SourceWorkspaceEdit {
        unique_id windowId;
        std::filesystem::path root;
        std::shared_ptr<LanguageClient> client;
        std::map<std::string, int> versions;
        JsonValue edit;
    };

    inline constexpr Event<LanguageServerInstalled> LANGUAGE_SERVER_INSTALLED;
    inline constexpr Event<LogMessage> LOG_MESSAGE;
    struct ProjectDirectoryQuery {
        unique_id windowId;
        std::filesystem::path &directory;
    };

    struct ActiveSourceQuery {
        unique_id windowId;
        std::optional<SymbolLocation> &location;
    };

    struct SaveModifiedSourcesRequest {
        unique_id windowId;
        bool &saved;
    };

    inline constexpr Signal<ActiveSourceQuery> QUERY_ACTIVE_SOURCE;
    inline constexpr Signal<SaveModifiedSourcesRequest> SAVE_MODIFIED_SOURCES;
    inline constexpr Signal<ProjectDirectoryQuery> QUERY_PROJECT_DIRECTORY;
    inline constexpr Event<std::filesystem::path> OPEN_PROJECT;
    struct TerminalCommand {
        std::vector<std::string> arguments;
        std::filesystem::path workingDirectory;
    };

    inline constexpr Event<TerminalCommand> RUN_TERMINAL_COMMAND;
    inline constexpr Event<Theme> APPEARANCE_CHANGED;
    inline constexpr Event<> TOGGLE_BOTTOM_PANEL;
    inline constexpr Event<> RUN_PROJECT;
    inline constexpr Event<> DEBUG_PROJECT;
    inline constexpr Event<> BUILD_PROJECT;
    inline constexpr Event<std::filesystem::path> OPEN_SOURCE_FILE;
    inline constexpr Event<std::filesystem::path> OPEN_MARKDOWN_PREVIEW;

    struct GitDiff {
        std::filesystem::path file;
        std::string path;
        std::string text;
    };

    inline constexpr Event<GitDiff> OPEN_GIT_DIFF;
    inline constexpr Event<std::filesystem::path> OPEN_LOCAL_HISTORY;

    struct RestSupportQuery {
        unique_id windowId;
        bool &supported;
    };

    struct RestRunRequest {
        std::filesystem::path path;
        std::string text;
        std::optional<std::size_t> line;
    };

    inline constexpr Signal<RestSupportQuery> QUERY_REST_SUPPORT;
    inline constexpr Event<RestRunRequest> RUN_REST_REQUEST;

    enum class FileAction {
        CREATE_DIRECTORY,
        CREATE_FILE,
        CREATE_HTTP_REQUEST,
        RENAME,
        MOVE,
        REMOVE,
        DUPLICATE,
        HISTORY
    };

    struct FileActionRequest {
        FileAction action;
        std::filesystem::path path;
        std::vector<std::filesystem::path> selection;
    };

    inline constexpr Event<FileActionRequest> FILE_ACTION_REQUESTED;
    inline constexpr Event<std::set<std::filesystem::path>> FILES_MOVED;

    inline constexpr Event<> SOURCE_DISK_CHECK_REQUESTED;
    inline constexpr Event<std::filesystem::path> SOURCE_GIT_STATE_CHANGED;
    struct GitFileColors {
        std::filesystem::path root;
        std::map<std::filesystem::path, Color> colors;
    };

    inline constexpr Event<GitFileColors> GIT_FILE_COLORS_CHANGED;

    struct SourceSymbols {
        std::filesystem::path path;
        std::vector<DocumentSymbol> symbols;
    };

    inline constexpr Event<SourceSymbols> ACTIVE_SOURCE_SYMBOLS_CHANGED;
    inline constexpr Event<SourceTreeSettings> SOURCE_TREE_SETTINGS_CHANGED;
    inline constexpr Event<bool> SET_SOURCE_TREE_EXPANDED;
    struct SourceNavigationPoint {
        std::filesystem::path path;
        TextPosition position;

        bool operator==(const SourceNavigationPoint &) const = default;
    };

    struct RestoreSourcePosition {
        unique_id windowId;
        const SourceNavigationPoint &point;
        bool &restored;
    };

    inline constexpr Event<SymbolLocation> NAVIGATE_SOURCE;
    inline constexpr Signal<RestoreSourcePosition> RESTORE_SOURCE_POSITION;
    inline constexpr Signal<SourceWorkspaceEdit> APPLY_SOURCE_WORKSPACE_EDIT;
    inline constexpr Event<std::filesystem::path> CLOSE_SOURCE_TAB;
    struct UndoTarget {
        unique_id windowId;
        std::function<void()> action;
    };

    inline constexpr Event<> UNDO;
    inline constexpr Signal<UndoTarget> UNDO_TARGET_CHANGED;
    inline constexpr Event<bool> UNDO_AVAILABILITY_CHANGED;
    inline constexpr Event<bool> SAVE_AVAILABILITY_CHANGED;
    inline constexpr Event<> SAVE_SOURCE;
    inline constexpr Event<> FIND_SOURCE;
    inline constexpr Event<> SEARCH_TEXT;
    inline constexpr Event<> SEARCH_SYMBOLS;
    inline constexpr Event<> SEARCH_FILES;
    inline constexpr Event<std::filesystem::path> SEARCH_DIRECTORY;
    inline constexpr Event<> REPLACE_SOURCE;
    inline constexpr Event<> CLOSE_ACTIVE_SOURCE;
    struct SourceStatus {
        std::optional<TextPosition> position;
        std::string fileType;
    };

    inline constexpr Event<SourceStatus> SOURCE_CARET_MOVED;
}
