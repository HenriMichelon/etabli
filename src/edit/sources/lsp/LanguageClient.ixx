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

export module etabli.edit.sources.lsp_client;

import std;
import etabli.json;
import etabli.edit.sources.lsp_process;
import etabli.edit.sources.lsp_types;

export namespace etabli::edit {

    class LanguageClient {
    public:
        using SymbolsCallback = lsp::SymbolsCallback;

        using CallbackDispatcher = std::function<void(std::function<void()>)>;
        LanguageClient(const LanguageServerDescription &description,
                       CallbackDispatcher dispatcher = {});

        ~LanguageClient();

        LanguageClient(const LanguageClient &) = delete;
        LanguageClient &operator=(const LanguageClient &) = delete;

        const auto &getDescription() const { return description; }

        bool start(const std::filesystem::path &rootDirectory);

        void stop();

        void update();

        bool isRunning() const { return running.load() && connected.load(); }

        bool hasDocuments() const { return !documents.empty(); }

        bool isStarting() const { return running.load() && connected.load() && !initialized.load(); }

        void openDocument(const std::filesystem::path &path,
                          const std::string &text);

        void updateDocument(const std::filesystem::path &path,
                            const std::string &text);

        void saveDocument(const std::filesystem::path &path);

        void closeDocument(const std::filesystem::path &path);

        void requestDocumentSymbols(const std::filesystem::path &path,
                                    const SymbolsCallback &onSymbols);

        using WorkspaceSymbolsCallback = lsp::WorkspaceSymbolsCallback;

        void requestWorkspaceSymbols(const std::string &query,
                                     const WorkspaceSymbolsCallback &onSymbols);

        using CompletionCallback = lsp::CompletionCallback;

        void requestCompletion(const std::filesystem::path &path,
                               std::size_t line,
                               std::size_t column,
                               const CompletionCallback &onItems);

        using HoverCallback = lsp::HoverCallback;
        void requestHover(const std::filesystem::path &path,
                          std::size_t line,
                          std::size_t column,
                          const HoverCallback &callback);

        using SignatureHelpCallback = lsp::SignatureHelpCallback;
        void requestSignatureHelp(const std::filesystem::path &path,
                                  std::size_t line,
                                  std::size_t column,
                                  const SignatureHelpCallback &callback);
        static SignatureHelp parseSignatureHelp(const etabli::JsonValue &result);

        using ReferencesCallback = lsp::ReferencesCallback;
        void requestReferences(const std::filesystem::path &path,
                               std::size_t line,
                               std::size_t column,
                               const ReferencesCallback &onLocations);

        using DefinitionCallback = lsp::DefinitionCallback;

        void requestDefinition(const std::filesystem::path &path,
                               std::size_t line,
                               std::size_t column,
                               const DefinitionCallback &onLocation);

        using FormattingCallback = lsp::FormattingCallback;
        void requestFormatting(const std::filesystem::path &path,
                               std::size_t tabSize,
                               bool insertSpaces,
                               const FormattingCallback &callback);

        bool supportsRename() const { return isRunning() && initialized.load() && renameSupported.load(); }
        std::map<std::string,
                 int>
        documentVersions() const;

        using RenameCallback = lsp::RenameCallback;
        void requestRename(const std::filesystem::path &path,
                           std::size_t line,
                           std::size_t column,
                           const std::string &name,
                           const RenameCallback &callback);
        struct DiagnosticsState {
            std::size_t client{0};
            std::size_t revision{0};
            int version{-1};
            bool running{false};
            bool operator==(const DiagnosticsState &) const = default;
        };
        DiagnosticsState diagnosticsState(const std::filesystem::path &path);

        std::vector<Diagnostic> getDiagnostics(const std::filesystem::path &path,
                                               const std::string &text);

        std::map<std::string,
                 std::vector<Diagnostic>>
        getAllDiagnostics();

        int documentVersion(const std::filesystem::path &path) const;

        static std::size_t utf16Column(std::string_view prefix);
        static std::size_t textOffset(const std::string &text,
                                      std::size_t line,
                                      std::size_t character);
        static std::string applyTextEdits(const std::string &text,
                                          const etabli::JsonValue &edits);

        static std::string pathToURI(const std::filesystem::path &path);

        static std::filesystem::path uriToPath(const std::string &uri);

    private:
        using ResponseHandler = std::function<void(const etabli::JsonValue &result)>;

        static constexpr auto READ_BUFFER_SIZE{16 * 1024};
        static constexpr std::int64_t TEXT_SYNC_FULL{1};
        static constexpr std::int64_t TEXT_SYNC_INCREMENTAL{2};
        static inline constexpr std::string_view HEADER_SEPARATOR{"\r\n\r\n"};
        static inline constexpr std::string_view CONTENT_LENGTH{"content-length"};

        const LanguageServerDescription description;
        const CallbackDispatcher callbackDispatcher;
        ServerProcess process;

        std::atomic<bool> running{false};
        std::atomic<bool> connected{false};
        std::atomic<bool> initialized{false};
        std::atomic<bool> renameSupported{false};
        std::atomic<int> nextRequestId{1};
        std::chrono::steady_clock::time_point initializeDeadline;

        std::thread reader;
        std::thread writer;

        std::mutex outgoingMutex;
        std::condition_variable outgoingCondition;
        std::deque<std::string> outgoing;
        std::atomic<bool> stopping{false};
        std::atomic<bool> shuttingDown{false};

        std::mutex handlersMutex;
        std::map<int, std::pair<ResponseHandler, bool>> handlers;

        std::mutex deferredMutex;
        std::vector<std::function<void()>> deferred;

        struct Document {
            std::string text;
            int version{0};
            std::size_t endLine{0};
            std::size_t endColumn{0};
        };

        struct PendingCompletion {
            int id;
            std::size_t line;
            std::size_t column;
            CompletionCallback callback;
            std::chrono::steady_clock::time_point deadline;
            std::chrono::steady_clock::time_point nextAttempt;
            bool inFlight{false};
        };

        std::map<std::string, PendingCompletion> completions;
        int completionSequence{0};
        std::shared_ptr<int> completionLifetime{std::make_shared<int>(0)};
        std::map<std::string, Document> documents;
        int nextDocumentVersion{0};

        inline static std::atomic<std::size_t> nextDiagnosticsClient{0};
        const std::size_t diagnosticsClient{++nextDiagnosticsClient};
        std::size_t diagnosticsRevision{0};
        struct DiagnosticSnapshot {
            std::size_t revision{0};
            int version{-1};
            std::vector<Diagnostic> items;
        };

        bool signatureHelpSupported{false};
        std::mutex diagnosticsMutex;
        std::map<std::string, DiagnosticSnapshot> diagnostics;
        std::atomic<bool> incrementalSync{false};
        bool saveSupported{false};
        bool saveIncludesText{false};

        void deferCallback(std::function<void()> callback) const;
        void sendCompletion(const std::string &uri);

        void readLoop();

        void writeLoop();

        void dispatch(const std::string &content);

        void onServerRequest(const etabli::JsonValue &message);

        void onInitialized(const etabli::JsonValue &result);

        void send(const etabli::JsonDocument &message);

        void sendNotification(const std::string &method,
                              const std::function<void(const etabli::JsonValue &)> &fillParams);

        void sendRequest(const std::string &method,
                         const std::function<void(const etabli::JsonValue &)> &fillParams,
                         const ResponseHandler &onResponse,
                         bool deferResponse = false);

        void whenInitialized(const std::function<void()> &operation);

        static std::vector<DocumentSymbol> parseSymbols(const etabli::JsonValue &value);

        static std::vector<CompletionItem> parseCompletion(const etabli::JsonValue &value);

        static std::optional<SymbolLocation> parseDefinition(const etabli::JsonValue &value);

        static void setEnd(Document &document,
                           const std::string &text);
    };

}
