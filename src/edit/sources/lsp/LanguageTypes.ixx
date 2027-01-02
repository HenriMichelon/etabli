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

export module etabli.edit.sources.lsp_types;

import std;
import etabli.json;

export namespace etabli::edit {
    enum class SymbolKind : std::uint32_t {
        FILE = 1,
        MODULE = 2,
        NAMESPACE = 3,
        PACKAGE = 4,
        CLASS = 5,
        METHOD = 6,
        PROPERTY = 7,
        FIELD = 8,
        CONSTRUCTOR = 9,
        ENUM = 10,
        INTERFACE = 11,
        FUNCTION = 12,
        VARIABLE = 13,
        CONSTANT = 14,
        STRING = 15,
        NUMBER = 16,
        BOOLEAN = 17,
        ARRAY = 18,
        OBJECT = 19,
        KEY = 20,
        NULL_VALUE = 21,
        ENUM_MEMBER = 22,
        STRUCT = 23,
        EVENT = 24,
        OPERATOR = 25,
        TYPE_PARAMETER = 26,
    };

    std::string symbolKindLabel(SymbolKind kind);

    struct Diagnostic {
        std::size_t line{}, column{}, endLine{}, endColumn{};
        int severity{1};
        std::string message;
        bool operator==(const Diagnostic &) const = default;
    };

    struct SymbolRange {
        std::size_t startLine{}, startColumn{}, endLine{}, endColumn{};

        bool operator==(const SymbolRange &) const = default;
    };

    struct DocumentSymbol {
        std::string name;
        std::string detail;
        SymbolKind kind{SymbolKind::VARIABLE};
        std::size_t line{0};
        std::size_t column{0};
        std::optional<SymbolRange> range;
        std::vector<DocumentSymbol> children;

        bool operator==(const DocumentSymbol &other) const = default;
    };

    struct SymbolLocation {
        std::filesystem::path path;
        std::size_t line{0};
        std::size_t column{0};
    };

    struct WorkspaceSymbol {
        std::string name;
        std::string container;
        SymbolKind kind{SymbolKind::VARIABLE};
        SymbolLocation location;
    };

    enum class CompletionKind : std::uint32_t {
        TEXT = 1,
        METHOD = 2,
        FUNCTION = 3,
        CONSTRUCTOR = 4,
        FIELD = 5,
        VARIABLE = 6,
        CLASS = 7,
        INTERFACE = 8,
        MODULE = 9,
        PROPERTY = 10,
        UNIT = 11,
        VALUE = 12,
        ENUM = 13,
        KEYWORD = 14,
        SNIPPET = 15,
        COLOR = 16,
        FILE = 17,
        REFERENCE = 18,
        FOLDER = 19,
        ENUM_MEMBER = 20,
        CONSTANT = 21,
        STRUCT = 22,
        EVENT = 23,
        OPERATOR = 24,
        TYPE_PARAMETER = 25,
    };

    struct CompletionTextEdit {
        SymbolRange range;
        std::string newText;

        bool operator==(const CompletionTextEdit &) const = default;
    };

    struct CompletionItem {
        std::string label;
        std::string detail;
        std::string insertText;
        CompletionKind kind{CompletionKind::TEXT};
        std::optional<CompletionTextEdit> textEdit;
        std::vector<CompletionTextEdit> additionalTextEdits;

        bool operator==(const CompletionItem &other) const = default;
    };

    struct LanguageServerDescription {
        std::string language;
        std::string languageId;
        std::vector<std::string> fileExtensions;
        std::vector<std::string> command;
        std::filesystem::path workingDirectory;
        std::function<void(const std::string &, const etabli::JsonValue &)> workspaceConfiguration;

        bool isAvailable() const { return !command.empty(); }

        bool matches(const std::string &fileName) const;
    };

    struct SignatureHelp {
        std::string label;
        std::string documentation;
        std::optional<std::pair<std::size_t, std::size_t>> parameter;
        std::size_t activeSignature{}, signatureCount{};
    };

    namespace lsp {
        using SymbolsCallback = std::function<void(const std::vector<DocumentSymbol> &symbols)>;
        using WorkspaceSymbolsCallback = std::function<void(const std::vector<WorkspaceSymbol> &symbols)>;
        using CompletionCallback = std::function<void(const std::vector<CompletionItem> &items)>;
        using HoverCallback = std::function<void(const std::string &)>;
        using SignatureHelpCallback = std::function<void(const SignatureHelp &)>;
        using ReferencesCallback = std::function<void(const std::vector<SymbolLocation> &)>;
        using DefinitionCallback = std::function<void(const std::optional<SymbolLocation> &location)>;
        using FormattingCallback = std::function<void(const etabli::JsonValue &)>;
        using RenameCallback = std::function<void(const etabli::JsonValue &workspaceEdit)>;
    }
}
