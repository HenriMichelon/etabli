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

module etabli.edit.sources.lsp_client;

import etabli.context;
import etabli.json;
import etabli.locale;
import etabli.log;

namespace etabli::edit {

    namespace {

        constexpr std::int64_t INSERT_TEXT_PLAIN{1};

        std::string lspText(const std::string_view text) {
            auto result = std::string{};
            result.reserve(text.size());
            for (auto offset = std::size_t{0}; offset < text.size();) {
                const auto byte = static_cast<unsigned char>(text[offset]);
                const auto size = byte < 0x80                    ? 1u
                                  : byte >= 0xc2 && byte <= 0xdf ? 2u
                                  : byte >= 0xe0 && byte <= 0xef ? 3u
                                  : byte >= 0xf0 && byte <= 0xf4 ? 4u
                                                                 : 0u;
                auto valid = size != 0 && offset + size <= text.size();
                for (auto i = 1u; valid && i < size; ++i) {
                    const auto next = static_cast<unsigned char>(text[offset + i]);
                    valid = (next & 0xc0) == 0x80;
                    if (i == 1) {
                        valid = valid && !(byte == 0xe0 && next < 0xa0) && !(byte == 0xed && next >= 0xa0) &&
                                !(byte == 0xf0 && next < 0x90) && !(byte == 0xf4 && next >= 0x90);
                    }
                }
                if (valid) {
                    result.append(text.substr(offset, size));
                    offset += size;
                } else {
                    result.append("\xef\xbf\xbd");
                    ++offset;
                }
            }
            return result;
        }

        std::string trim(const std::string &text) {
            const auto first = text.find_first_not_of(" \t");
            if (first == std::string::npos) {
                return {};
            }
            return text.substr(first, text.find_last_not_of(" \t") - first + 1);
        }

        std::string formatCppHover(const std::string &text,
                                   const std::string &sourceDocumentation = {}) {
            auto parts = std::vector<std::string>{};
            for (auto start = std::size_t{0}; start < text.size();) {
                const auto end = text.find("\n\n", start);
                auto part = text.substr(start, end == std::string::npos ? end : end - start);
                while (!part.empty() && part.front() == '\n') {
                    part.erase(0, 1);
                }
                while (!part.empty() && part.back() == '\n') {
                    part.pop_back();
                }
                if (!part.empty()) {
                    parts.push_back(std::move(part));
                }
                if (end == std::string::npos) {
                    break;
                }
                start = end + 2;
            }
            if (parts.empty()) {
                return {};
            }
            if (!parts.front().starts_with("function ") && !parts.front().starts_with("instance-method ") &&
                !parts.front().starts_with("static-method ") && !parts.front().starts_with("variable ") &&
                !parts.front().starts_with("field ") && !parts.front().starts_with("class ") &&
                !parts.front().starts_with("struct ") && !parts.front().starts_with("enum ") &&
                !parts.front().starts_with("namespace ") && !parts.front().starts_with("type-alias ") &&
                !parts.front().starts_with("constructor ") && !parts.front().starts_with("destructor ") &&
                !parts.front().starts_with("method ")) {
                return text;
            }
            auto provider = std::string{};
            auto documentation = std::string{};
            auto metadata = std::vector<std::pair<std::string, bool>>{};
            auto parameters = false;
            auto returnType = std::string{};
            const auto headingSpace = parts.front().find(' ');
            const auto symbol = parts.front().substr(headingSpace + 1);
            const auto append = [](std::string &target, const std::string &part) {
                if (!target.empty()) {
                    target += "\n\n";
                }
                target += part;
            };
            for (auto i = std::size_t{1}; i < parts.size(); ++i) {
                const auto &part = parts[i];
                if (part.starts_with("// In ") || part.starts_with("In namespace ") || part.starts_with("In class ") ||
                    part.starts_with("In struct ")) {
                    break;
                }
                if (i + 1 == parts.size() && !returnType.empty() && part.starts_with(returnType + " " + symbol + "(")) {
                    break;
                }
                if (part.starts_with("provided by ")) {
                    provider = part;
                    continue;
                }
                if (part.starts_with("Parameters:")) {
                    parameters = true;
                    metadata.emplace_back(part, true);
                    continue;
                }
                if (parameters && part.starts_with("- ")) {
                    metadata.emplace_back(part, true);
                    continue;
                }
                parameters = false;
                if (part.starts_with("→ ") || part.starts_with("Return type:")) {
                    if (part.starts_with("→ ")) {
                        returnType = trim(part.substr(std::string{"→ "}.size()));
                    }
                    metadata.emplace_back(part, true);
                } else if (part.starts_with("Type:") || part.starts_with("Value =") || part.starts_with("Size:") ||
                           part.starts_with("Offset:") || part.starts_with("Alignment:")) {
                    metadata.emplace_back(part, false);
                } else {
                    append(documentation, part);
                }
            }
            if (!sourceDocumentation.empty()) {
                documentation = sourceDocumentation;
            }
            auto formatted = parts.front();
            if (!provider.empty()) {
                formatted += "\n" + provider;
            }
            if (!documentation.empty()) {
                append(formatted, documentation);
            }
            for (const auto &[part, functionType] : metadata) {
                if (documentation.empty() || !functionType) {
                    append(formatted, part);
                }
            }
            return formatted;
        }

        std::string declarationDocumentation(const std::string &source,
                                             const std::size_t line) {
            auto start = std::size_t{0};
            for (auto i = std::size_t{0}; i < line; ++i) {
                const auto end = source.find('\n', start);
                if (end == std::string::npos) {
                    return {};
                }
                start = end + 1;
            }
            auto before = start;
            auto comment = std::string{};
            for (auto count = 0; before > 0 && count < 32; ++count) {
                auto end = before;
                if (source[end - 1] == '\n') {
                    --end;
                }
                if (end > 0 && source[end - 1] == '\r') {
                    --end;
                }
                const auto newline = end == 0 ? std::string::npos : source.rfind('\n', end - 1);
                const auto begin = newline == std::string::npos ? 0 : newline + 1;
                const auto text = trim(source.substr(begin, end - begin));
                if (text.starts_with("///") || text.starts_with("//!")) {
                    comment = trim(text.substr(3)) + (comment.empty() ? "" : "\n" + comment);
                    before = begin;
                    continue;
                }
                if (!comment.empty()) {
                    break;
                }
                if (text.ends_with("*/")) {
                    const auto open = source.rfind("/*", end - 2);
                    if (open == std::string::npos ||
                        !(source.compare(open, 3, "/**") == 0 || source.compare(open, 3, "/*!") == 0)) {
                        return {};
                    }
                    const auto close = source.find("*/", open + 3);
                    if (close != end - 2) {
                        return {};
                    }
                    const auto body = source.substr(open + 3, close - open - 3);
                    auto stream = std::istringstream{body};
                    auto part = std::string{};
                    while (std::getline(stream, part)) {
                        if (!part.empty() && part.back() == '\r') {
                            part.pop_back();
                        }
                        part = trim(part);
                        if (part.starts_with('*')) {
                            part = trim(part.substr(1));
                        }
                        if (!comment.empty()) {
                            comment += '\n';
                        }
                        comment += part;
                    }
                    break;
                }
                if (text.find_first_of(";{}") != std::string::npos || text.starts_with("//")) {
                    return {};
                }
                before = begin;
            }
            while (!comment.empty() && comment.back() == '\n') {
                comment.pop_back();
            }
            return comment;
        }

    }

    LanguageClient::LanguageClient(const LanguageServerDescription &description,
                                   CallbackDispatcher dispatcher)
        : description{description},
          callbackDispatcher{std::move(dispatcher)} {}

    void LanguageClient::deferCallback(std::function<void()> callback) const {
        auto guarded = [lifetime = std::weak_ptr{completionLifetime}, callback = std::move(callback)] {
            if (!lifetime.expired()) {
                callback();
            }
        };
        if (callbackDispatcher) {
            callbackDispatcher(std::move(guarded));
        } else {
            etabli::ctx().defer.push(std::move(guarded));
        }
    }

    LanguageClient::~LanguageClient() { stop(); }

    std::string LanguageClient::pathToURI(const std::filesystem::path &path) {
        auto error = std::error_code{};
        const auto absolute = std::filesystem::absolute(path, error);
        const auto utf8 = (error ? path : absolute).lexically_normal().generic_u8string();
        std::string normalized{utf8.begin(), utf8.end()};
        auto uri = std::string{"file://"};
#ifdef _WIN32
        if (normalized.starts_with("//")) {
            normalized.erase(0, 2);
            uri += normalized.substr(0, normalized.find('/'));
            normalized.erase(0, normalized.find('/'));
        }
#endif
        if (!normalized.empty() && (normalized.front() != '/')) {
            uri += '/';
        }
        for (const auto c : normalized) {
            if ((std::isalnum(static_cast<unsigned char>(c)) != 0) ||
                (std::string_view{"-._~/:"}.find(c) != std::string_view::npos)) {
                uri += c;
            } else {
                uri += std::format("%{:02X}", static_cast<unsigned char>(c));
            }
        }
        return uri;
    }

    std::filesystem::path LanguageClient::uriToPath(const std::string &uri) {
        static const auto scheme = std::string{"file://"};
        if (!uri.starts_with(scheme)) {
            return {};
        }
        auto start = scheme.size();
        auto path = std::string{};
        if (uri.compare(start, 10, "localhost/") == 0) {
            start += 9;
        } else if (start < uri.size() && uri[start] != '/') {
#ifdef _WIN32
            path = "//";
#else
            return {};
#endif
        }
        const auto hexValue = [](const char c) {
            if ((c >= '0') && (c <= '9')) {
                return c - '0';
            }
            if ((c >= 'a') && (c <= 'f')) {
                return (c - 'a') + 10;
            }
            if ((c >= 'A') && (c <= 'F')) {
                return (c - 'A') + 10;
            }
            return -1;
        };
        for (auto index = start; index < uri.size(); index++) {
            if ((uri[index] == '%') && ((index + 2) < uri.size())) {
                const auto high = hexValue(uri[index + 1]);
                const auto low = hexValue(uri[index + 2]);
                if ((high >= 0) && (low >= 0)) {
                    path += static_cast<char>((high * 16) + low);
                    index += 2;
                    continue;
                }
            }
            path += uri[index];
        }

        if ((path.size() > 2) && (path.front() == '/') && (std::isalpha(static_cast<unsigned char>(path[1])) != 0) &&
            (path[2] == ':')) {
            path.erase(0, 1);
        }
        if (path.empty() || path.contains('\0')) {
            return {};
        }
        return std::filesystem::path{std::u8string{path.begin(), path.end()}};
    }

    bool LanguageClient::start(const std::filesystem::path &rootDirectory) {
        if (running.load()) {
            return true;
        }
        if (!description.isAvailable()) {
            return false;
        }

        const auto &command = description.command;
        auto workingDirectory = description.workingDirectory;
        if (workingDirectory.empty()) {
            workingDirectory = rootDirectory;
        }
        if (!process.start(command, workingDirectory)) {
            const auto &executable = command.front();
            etabli::Log::error(std::vformat(etabli::_T("log_lsp_start_error"),
                                            std::make_format_args(description.language, executable)));
            return false;
        }
        completionLifetime = std::make_shared<int>(0);
        running = true;
        connected = true;
        initialized = false;
        initializeDeadline = std::chrono::steady_clock::now() + std::chrono::seconds{15};
        stopping = false;
        shuttingDown = false;
        reader = std::thread{[this] { readLoop(); }};
        writer = std::thread{[this] { writeLoop(); }};

        const auto rootURI = pathToURI(rootDirectory);
        const auto utf8Name = rootDirectory.filename().u8string();
        const std::string rootName{utf8Name.begin(), utf8Name.end()};
        sendRequest(
            "initialize",
            [&](const etabli::JsonValue &params) {
                params.setNull("processId");
                params.set("rootUri", rootURI);
                const auto &folder = params.setArray("workspaceFolders").addObject();
                folder.set("uri", rootURI);
                folder.set("name", rootName);
                const auto &capabilities = params.setObject("capabilities");
                const auto workspace = capabilities.setObject("workspace");
                workspace.set("configuration", true);
                workspace.setObject("workspaceEdit").set("documentChanges", true);
                capabilities.setObject("general").setArray("positionEncodings").add("utf-16");
                const auto &textDocument = capabilities.setObject("textDocument");
                textDocument.setObject("synchronization").set("didSave", true);
                textDocument.setObject("documentSymbol").set("hierarchicalDocumentSymbolSupport", true);
                textDocument.setObject("hover").setArray("contentFormat").add("plaintext");
                const auto signature = textDocument.setObject("signatureHelp").setObject("signatureInformation");
                signature.setArray("documentationFormat").add("plaintext");
                signature.setObject("parameterInformation").set("labelOffsetSupport", true);
                signature.set("activeParameterSupport", true);

                textDocument.setObject("completion").setObject("completionItem").set("snippetSupport", false);
            },
            [this, lifetime = std::weak_ptr<int>{completionLifetime}](const etabli::JsonValue &result) {
                if (!lifetime.expired()) {
                    onInitialized(result);
                }
            },
            true);
        return true;
    }

    void LanguageClient::stop() {
        if (!running.load()) {
            completionLifetime.reset();
            return;
        }
        shuttingDown = true;
        if (connected && initialized) {
            sendRequest("shutdown", nullptr, [this](const JsonValue &) { sendNotification("exit", nullptr); });
        } else if (connected) {
            sendNotification("exit", nullptr);
        }
        process.terminate();
        {
            auto lock = std::scoped_lock{outgoingMutex};
            stopping = true;
            outgoing.clear();
        }
        outgoingCondition.notify_all();
        if (writer.joinable()) {
            writer.join();
        }
        process.closeInput();
        if (reader.joinable()) {
            reader.join();
        }
        completionLifetime.reset();
        process.closeOutput();
        running = false;
        connected = false;
        initialized = false;
        {
            auto lock = std::scoped_lock{handlersMutex};
            handlers.clear();
        }
        {
            auto lock = std::scoped_lock{deferredMutex};
            deferred.clear();
        }
        completions.clear();
        documents.clear();
        auto lock = std::scoped_lock{diagnosticsMutex};
        diagnostics.clear();
    }

    void LanguageClient::setEnd(Document &document,
                                const std::string &text) {
        document.text = text;
        const auto lastBreak = text.find_last_of('\n');
        document.endLine = static_cast<std::size_t>(std::ranges::count(text, '\n'));
        document.endColumn = utf16Column(
            std::string_view{text}.substr(lastBreak == std::string::npos ? 0 : lastBreak + 1));
    }

    void LanguageClient::openDocument(const std::filesystem::path &path,
                                      const std::string &text) {
        if (!isRunning()) {
            return;
        }
        const auto uri = pathToURI(path);
        if (documents.contains(uri)) {
            updateDocument(path, text);
            return;
        }
        auto &opened = documents[uri];
        const auto version = opened.version = ++nextDocumentVersion;
        auto utf8Text = lspText(text);
        setEnd(opened, utf8Text);
        whenInitialized([this, uri, version, text = std::move(utf8Text)] {
            sendNotification("textDocument/didOpen", [&](const etabli::JsonValue &params) {
                const auto &document = params.setObject("textDocument");
                document.set("uri", uri);
                auto language = description.languageId;
                if (language == "cpp" && uri.ends_with(".c")) {
                    language = "c";
                } else if (language == "javascript") {
                    if (uri.ends_with(".ts")) {
                        language = "typescript";
                    } else if (uri.ends_with(".tsx")) {
                        language = "typescriptreact";
                    } else if (uri.ends_with(".jsx")) {
                        language = "javascriptreact";
                    }
                }
                document.set("languageId", language);
                document.set("version", version);
                document.set("text", text);
            });
        });
    }

    void LanguageClient::updateDocument(const std::filesystem::path &path,
                                        const std::string &text) {
        if (!isRunning()) {
            return;
        }
        const auto uri = pathToURI(path);
        const auto opened = documents.find(uri);
        if (opened == documents.end()) {
            openDocument(path, text);
            return;
        }
        if (opened->second.text == text) {
            return;
        }
        {
            auto lock = std::scoped_lock{diagnosticsMutex};
            diagnostics.erase(uri);
        }
        const auto version = opened->second.version = ++nextDocumentVersion;
        const auto endLine = opened->second.endLine;
        const auto endColumn = opened->second.endColumn;
        auto utf8Text = lspText(text);
        setEnd(opened->second, utf8Text);
        whenInitialized([this, uri, version, text = std::move(utf8Text), endLine, endColumn] {
            sendNotification("textDocument/didChange", [&](const etabli::JsonValue &params) {
                const auto &document = params.setObject("textDocument");
                document.set("uri", uri);
                document.set("version", version);
                const auto &change = params.setArray("contentChanges").addObject();
                if (incrementalSync.load()) {
                    const auto &range = change.setObject("range");
                    const auto &start = range.setObject("start");
                    start.set("line", 0);
                    start.set("character", 0);
                    const auto &end = range.setObject("end");
                    end.set("line", endLine);
                    end.set("character", endColumn);
                }
                change.set("text", text);
            });
        });
    }

    void LanguageClient::saveDocument(const std::filesystem::path &path) {
        const auto uri = pathToURI(path);
        const auto opened = documents.find(uri);
        if (!isRunning() || opened == documents.end()) {
            return;
        }
        whenInitialized([this, uri, text = opened->second.text] {
            if (saveSupported) {
                sendNotification("textDocument/didSave", [&](const JsonValue &params) {
                    params.setObject("textDocument").set("uri", uri);
                    if (saveIncludesText) {
                        params.set("text", text);
                    }
                });
            }
        });
    }

    void LanguageClient::closeDocument(const std::filesystem::path &path) {
        if (!isRunning()) {
            return;
        }
        const auto uri = pathToURI(path);
        completions.erase(uri);
        {
            auto lock = std::scoped_lock{diagnosticsMutex};
            diagnostics.erase(uri);
        }
        if (documents.erase(uri) == 0) {
            return;
        }
        whenInitialized([this, uri] {
            sendNotification("textDocument/didClose", [&](const etabli::JsonValue &params) {
                params.setObject("textDocument").set("uri", uri);
            });
        });
    }

    void LanguageClient::requestDocumentSymbols(const std::filesystem::path &path,
                                                const SymbolsCallback &onSymbols) {
        if (!isRunning() || !onSymbols) {
            return;
        }
        const auto uri = pathToURI(path);
        whenInitialized([this, uri, onSymbols] {
            sendRequest(
                "textDocument/documentSymbol",
                [&](const etabli::JsonValue &params) { params.setObject("textDocument").set("uri", uri); },
                [this, onSymbols](const etabli::JsonValue &result) {
                    auto symbols = parseSymbols(result);
                    deferCallback([onSymbols, symbols = std::move(symbols)] { onSymbols(symbols); });
                });
        });
    }

    void LanguageClient::requestWorkspaceSymbols(const std::string &query,
                                                 const WorkspaceSymbolsCallback &onSymbols) {
        if (!onSymbols) {
            return;
        }
        if (!isRunning()) {
            onSymbols({});
            return;
        }
        whenInitialized([this, query, onSymbols] {
            sendRequest(
                "workspace/symbol",
                [&query](const etabli::JsonValue &params) { params.set("query", query); },
                [this, onSymbols](const etabli::JsonValue &result) {
                    auto symbols = std::vector<WorkspaceSymbol>{};
                    if (result.isArray()) {
                        for (const auto &entry : result.getValues()) {
                            if (!entry.isObject()) {
                                continue;
                            }
                            const auto location = entry["location"];
                            if (!location["range"].isObject()) {
                                continue;
                            }
                            const auto parsed = parseDefinition(location);
                            if (!parsed) {
                                continue;
                            }
                            symbols.push_back({.name = entry.getString("name", {}),
                                               .container = entry.getString("containerName", {}),
                                               .kind = static_cast<SymbolKind>(entry.getInteger("kind", 13)),
                                               .location = *parsed});
                        }
                    }
                    deferCallback([onSymbols, symbols = std::move(symbols)] { onSymbols(symbols); });
                },
                true);
        });
    }

    void LanguageClient::requestCompletion(const std::filesystem::path &path,
                                           const std::size_t line,
                                           const std::size_t column,
                                           const CompletionCallback &onItems) {
        if (!onItems) {
            return;
        }
        if (!isRunning()) {
            onItems({});
            return;
        }
        const auto uri = pathToURI(path);
        const auto now = std::chrono::steady_clock::now();
        completions.insert_or_assign(uri,
                                     PendingCompletion{.id = ++completionSequence,
                                                       .line = line,
                                                       .column = column,
                                                       .callback = onItems,
                                                       .deadline = now + std::chrono::seconds{5},
                                                       .nextAttempt = now});
        sendCompletion(uri);
    }

    void LanguageClient::sendCompletion(const std::string &uri) {
        const auto found = completions.find(uri);
        if (found == completions.end() || found->second.inFlight) {
            return;
        }
        auto &pending = found->second;
        pending.inFlight = true;
        const auto id = pending.id;
        const auto line = pending.line;
        const auto column = pending.column;
        whenInitialized([this, uri, id, line, column] {
            const auto found = completions.find(uri);
            if (found == completions.end() || found->second.id != id) {
                return;
            }
            sendRequest(
                "textDocument/completion",
                [&](const etabli::JsonValue &params) {
                    params.setObject("textDocument").set("uri", uri);
                    const auto &position = params.setObject("position");
                    position.set("line", line);
                    position.set("character", column);
                },
                [this, uri, id, lifetime = std::weak_ptr<int>{completionLifetime}](const etabli::JsonValue &result) {
                    if (lifetime.expired()) {
                        return;
                    }
                    const auto found = completions.find(uri);
                    if (found == completions.end() || found->second.id != id) {
                        return;
                    }
                    auto items = parseCompletion(result);
                    const auto now = std::chrono::steady_clock::now();
                    if (items.empty() && description.languageId == "cpp" && now < found->second.deadline) {
                        found->second.inFlight = false;
                        found->second.nextAttempt = now + std::chrono::milliseconds{250};
                        return;
                    }
                    auto callback = std::move(found->second.callback);
                    completions.erase(found);
                    callback(items);
                },
                true);
        });
    }

    void LanguageClient::update() {
        if (!isRunning()) {
            return;
        }
        const auto now = std::chrono::steady_clock::now();
        if (isStarting() && now >= initializeDeadline) {
            Log::warning(std::vformat(_T("log_lsp_timeout"), std::make_format_args(description.language)));
            stop();
            return;
        }
        auto ready = std::vector<std::string>{};
        auto expired = std::vector<CompletionCallback>{};
        std::erase_if(completions, [&](const auto &entry) {
            if (now >= entry.second.deadline) {
                expired.push_back(entry.second.callback);
                return true;
            }
            if (!entry.second.inFlight && now >= entry.second.nextAttempt) {
                ready.push_back(entry.first);
            }
            return false;
        });
        for (const auto &uri : ready) {
            sendCompletion(uri);
        }
        for (const auto &callback : expired) {
            callback({});
        }
    }

    void LanguageClient::requestReferences(const std::filesystem::path &path,
                                           const std::size_t line,
                                           const std::size_t column,
                                           const ReferencesCallback &onLocations) {
        if (!onLocations) {
            return;
        }
        if (!isRunning()) {
            onLocations({});
            return;
        }
        const auto uri = pathToURI(path);
        whenInitialized([this, uri, line, column, onLocations] {
            sendRequest(
                "textDocument/references",
                [&](const etabli::JsonValue &params) {
                    params.setObject("textDocument").set("uri", uri);
                    const auto &position = params.setObject("position");
                    position.set("line", line);
                    position.set("character", column);
                    params.setObject("context").set("includeDeclaration", false);
                },
                [this, onLocations](const etabli::JsonValue &result) {
                    auto locations = std::vector<SymbolLocation>{};
                    if (result.isArray()) {
                        for (const auto &entry : result.getValues()) {
                            if (auto location = parseDefinition(entry)) {
                                locations.push_back(*location);
                            }
                        }
                    }
                    deferCallback([onLocations, locations = std::move(locations)] { onLocations(locations); });
                },
                true);
        });
    }

    SignatureHelp LanguageClient::parseSignatureHelp(const etabli::JsonValue &result) {
        auto help = SignatureHelp{};
        const auto signatures = result["signatures"];
        if (!signatures.isArray()) {
            return help;
        }
        const auto entries = signatures.getValues();
        if (entries.empty()) {
            return help;
        }
        const auto index = result.getInteger("activeSignature", 0);
        help.activeSignature = index >= 0 && static_cast<std::size_t>(index) < entries.size() ? index : 0;
        help.signatureCount = entries.size();
        const auto signature = entries[help.activeSignature];
        help.label = signature.getString("label", {});
        const auto documentation = [](const etabli::JsonValue &value) {
            return value.isString()   ? value.getString()
                   : value.isObject() ? value.getString("value", {})
                                      : std::string{};
        };
        help.documentation = documentation(signature["documentation"]);
        const auto parameters = signature["parameters"];
        if (!parameters.isArray()) {
            return help;
        }
        const auto values = parameters.getValues();
        if (values.empty()) {
            return help;
        }
        const auto active = signature.getInteger("activeParameter", result.getInteger("activeParameter", 0));
        const auto activeIndex = active >= 0 && static_cast<std::size_t>(active) < values.size()
                                     ? static_cast<std::size_t>(active)
                                     : 0;
        const auto parameter = values[activeIndex];
        const auto label = parameter["label"];
        if (label.isString()) {
            const auto opening = help.label.find('(');
            auto offset = opening == std::string::npos ? 0 : opening + 1;
            for (std::size_t i = 0; i < values.size(); ++i) {
                const auto part = values[i]["label"];
                if (!part.isString() || part.getString().empty()) {
                    continue;
                }
                const auto start = help.label.find(part.getString(), offset);
                if (start == std::string::npos) {
                    continue;
                }
                offset = start + part.getString().size();
                if (i == activeIndex) {
                    help.parameter = std::pair{start, offset};
                    break;
                }
            }
        } else if (label.isArray()) {
            const auto offsets = label.getValues();
            if (offsets.size() == 2) {
                const auto start = offsets[0].getInteger(-1);
                const auto end = offsets[1].getInteger(-1);
                if (start >= 0 && end > start && static_cast<std::size_t>(end) <= utf16Column(help.label)) {
                    try {
                        const auto from = textOffset(help.label, 0, start);
                        const auto to = textOffset(help.label, 0, end);
                        if (from < to) {
                            help.parameter = std::pair{from, to};
                        }
                    } catch (const std::exception &) {
                    }
                }
            }
        }
        const auto detail = documentation(parameter["documentation"]);
        if (!detail.empty()) {
            if (!help.documentation.empty()) {
                help.documentation += "\n\n";
            }
            help.documentation += detail;
        }
        return help;
    }

    void LanguageClient::requestSignatureHelp(const std::filesystem::path &path,
                                              const std::size_t line,
                                              const std::size_t column,
                                              const SignatureHelpCallback &callback) {
        if (!isRunning() || !callback) {
            if (callback) {
                callback({});
            }
            return;
        }
        const auto uri = pathToURI(path);
        const auto lifetime = std::weak_ptr<int>{completionLifetime};
        whenInitialized([this, uri, line, column, callback, lifetime] {
            if (!signatureHelpSupported) {
                deferCallback([callback, lifetime] {
                    if (!lifetime.expired()) {
                        callback({});
                    }
                });
                return;
            }
            sendRequest(
                "textDocument/signatureHelp",
                [&](const etabli::JsonValue &params) {
                    params.setObject("textDocument").set("uri", uri);
                    const auto position = params.setObject("position");
                    position.set("line", line);
                    position.set("character", column);
                },
                [callback, lifetime](const etabli::JsonValue &result) {
                    if (!lifetime.expired()) {
                        callback(parseSignatureHelp(result));
                    }
                },
                true);
        });
    }

    void LanguageClient::requestHover(const std::filesystem::path &path,
                                      const std::size_t line,
                                      const std::size_t column,
                                      const HoverCallback &callback) {
        if (!isRunning() || !callback) {
            if (callback) {
                callback({});
            }
            return;
        }
        const auto uri = pathToURI(path);
        const auto lifetime = std::weak_ptr<int>{completionLifetime};
        whenInitialized([this, uri, line, column, callback, lifetime] {
            sendRequest(
                "textDocument/hover",
                [&](const etabli::JsonValue &params) {
                    params.setObject("textDocument").set("uri", uri);
                    const auto &position = params.setObject("position");
                    position.set("line", line);
                    position.set("character", column);
                },
                [this, uri, line, column, callback, lifetime](const etabli::JsonValue &result) {
                    auto text = std::string{};
                    const auto append = [&text](const etabli::JsonValue &value) {
                        const auto part = value.isString()   ? value.getString()
                                          : value.isObject() ? value.getString("value", {})
                                                             : std::string{};
                        if (part.empty()) {
                            return;
                        }
                        if (!text.empty()) {
                            text += "\n\n";
                        }
                        text += part;
                    };
                    const auto contents = result["contents"];
                    if (contents.isArray()) {
                        for (const auto &value : contents.getValues()) {
                            append(value);
                        }
                    } else {
                        append(contents);
                    }
                    deferCallback([this, uri, line, column, callback, lifetime, text = std::move(text)] {
                        if (lifetime.expired()) {
                            return;
                        }
                        if (text.empty() || (description.languageId != "cpp" && description.languageId != "c")) {
                            callback(text);
                            return;
                        }
                        callback(formatCppHover(text));
                        sendRequest(
                            "textDocument/declaration",
                            [&](const etabli::JsonValue &params) {
                                params.setObject("textDocument").set("uri", uri);
                                const auto position = params.setObject("position");
                                position.set("line", line);
                                position.set("character", column);
                            },
                            [this, callback, text, lifetime](const etabli::JsonValue &result) {
                                if (lifetime.expired()) {
                                    return;
                                }
                                const auto location = parseDefinition(result);
                                if (!location) {
                                    return;
                                }
                                auto source = std::string{};
                                const auto opened = documents.find(pathToURI(location->path));
                                if (opened != documents.end()) {
                                    source = opened->second.text;
                                } else {
                                    auto stream = std::ifstream{location->path, std::ios::binary};
                                    if (!stream) {
                                        return;
                                    }
                                    source.assign(std::istreambuf_iterator<char>{stream}, {});
                                }
                                const auto documentation = declarationDocumentation(source, location->line);
                                if (documentation.empty()) {
                                    return;
                                }
                                callback(formatCppHover(text, documentation));
                            },
                            true);
                    });
                });
        });
    }

    void LanguageClient::requestDefinition(const std::filesystem::path &path,
                                           const std::size_t line,
                                           const std::size_t column,
                                           const DefinitionCallback &onLocation) {
        if (!isRunning() || !onLocation) {
            return;
        }
        const auto uri = pathToURI(path);
        whenInitialized([this, uri, line, column, onLocation] {
            sendRequest(
                "textDocument/definition",
                [&](const etabli::JsonValue &params) {
                    params.setObject("textDocument").set("uri", uri);
                    const auto &position = params.setObject("position");
                    position.set("line", line);
                    position.set("character", column);
                },
                [this, onLocation](const etabli::JsonValue &result) {
                    auto location = parseDefinition(result);
                    deferCallback([onLocation, location = std::move(location)] { onLocation(location); });
                });
        });
    }

    LanguageClient::DiagnosticsState LanguageClient::diagnosticsState(const std::filesystem::path &path) {
        const auto uri = pathToURI(path);
        const auto opened = documents.find(uri);
        auto lock = std::scoped_lock{diagnosticsMutex};
        const auto found = diagnostics.find(uri);
        return {diagnosticsClient,
                found == diagnostics.end() ? 0 : found->second.revision,
                opened == documents.end() ? -1 : opened->second.version,
                isRunning()};
    }

    std::vector<Diagnostic> LanguageClient::getDiagnostics(const std::filesystem::path &path,
                                                           const std::string &text) {
        const auto uri = pathToURI(path);
        const auto opened = documents.find(uri);
        if (!isRunning() || opened == documents.end() || opened->second.text != lspText(text)) {
            return {};
        }
        auto lock = std::scoped_lock{diagnosticsMutex};
        const auto found = diagnostics.find(uri);
        if (found == diagnostics.end() ||
            (found->second.version >= 0 && found->second.version != opened->second.version)) {
            return {};
        }
        return found->second.items;
    }

    std::map<std::string,
             std::vector<Diagnostic>>
    LanguageClient::getAllDiagnostics() {
        auto result = std::map<std::string, std::vector<Diagnostic>>{};
        if (!isRunning()) {
            return result;
        }
        auto lock = std::scoped_lock{diagnosticsMutex};
        for (const auto &[uri, snapshot] : diagnostics) {
            const auto opened = documents.find(uri);
            if (opened != documents.end() && snapshot.version >= 0 && snapshot.version != opened->second.version) {
                continue;
            }
            if (!snapshot.items.empty()) {
                result.emplace(uri, snapshot.items);
            }
        }
        return result;
    }

    int LanguageClient::documentVersion(const std::filesystem::path &path) const {
        const auto found = documents.find(pathToURI(path));
        return found == documents.end() ? -1 : found->second.version;
    }

    std::size_t LanguageClient::utf16Column(const std::string_view prefix) {
        auto units = std::size_t{0};
        for (const unsigned char byte : prefix) {
            if ((byte & 0xc0) != 0x80) {
                units += byte >= 0xf0 ? 2 : 1;
            }
        }
        return units;
    }

    std::size_t LanguageClient::textOffset(const std::string &text,
                                           const std::size_t line,
                                           const std::size_t character) {
        auto offset = std::size_t{0};
        for (auto row = std::size_t{0}; row < line; ++row) {
            const auto next = text.find('\n', offset);
            if (next == std::string::npos) {
                throw std::runtime_error(etabli::_T("message_invalid_edit_line"));
            }
            offset = next + 1;
        }
        auto units = std::size_t{0};
        while (units < character) {
            if (offset >= text.size() || text[offset] == '\n' || text[offset] == '\r') {
                throw std::runtime_error(etabli::_T("message_invalid_edit_column"));
            }
            const auto byte = static_cast<unsigned char>(text[offset]);
            const auto size = byte < 0x80 ? 1u : byte < 0xe0 ? 2u : byte < 0xf0 ? 3u : 4u;
            if ((byte >= 0x80 && byte < 0xc2) || byte > 0xf4 || offset + size > text.size()) {
                throw std::runtime_error(etabli::_T("message_invalid_utf_8"));
            }
            for (auto i = 1u; i < size; ++i) {
                if ((static_cast<unsigned char>(text[offset + i]) & 0xc0) != 0x80) {
                    throw std::runtime_error(etabli::_T("message_invalid_utf_8"));
                }
            }
            units += size == 4 ? 2 : 1;
            offset += size;
        }
        if (units != character) {
            throw std::runtime_error(etabli::_T("message_edit_splits_a_surrogate_pair"));
        }
        return offset;
    }

    std::string LanguageClient::applyTextEdits(const std::string &text,
                                               const etabli::JsonValue &edits) {
        struct Edit {
            std::size_t start;
            std::size_t end;
            std::string text;
        };

        auto replacements = std::vector<Edit>{};
        if (!edits.isArray()) {
            throw std::runtime_error(etabli::_T("message_invalid_text_edits"));
        }
        for (const auto &edit : edits.getValues()) {
            const auto range = edit["range"];
            const auto offset = [&](const etabli::JsonValue &position) {
                const auto line = position.getInteger("line", -1);
                const auto character = position.getInteger("character", -1);
                if (line < 0 || character < 0) {
                    throw std::runtime_error(etabli::_T("message_invalid_edit_position"));
                }
                return textOffset(text, static_cast<std::size_t>(line), static_cast<std::size_t>(character));
            };
            if (!edit["newText"].isString()) {
                throw std::runtime_error(etabli::_T("message_invalid_replacement"));
            }
            replacements.push_back({offset(range["start"]), offset(range["end"]), edit.getString("newText", {})});
        }
        std::ranges::stable_sort(replacements, [](const Edit &a, const Edit &b) { return a.start > b.start; });
        auto result = text;
        auto limit = text.size();
        for (const auto &edit : replacements) {
            if (edit.start > edit.end || edit.end > limit) {
                throw std::runtime_error(etabli::_T("message_overlapping_text_edits"));
            }
            result.replace(edit.start, edit.end - edit.start, edit.text);
            limit = edit.start;
        }
        return result;
    }

    void LanguageClient::requestFormatting(const std::filesystem::path &path,
                                           const std::size_t tabSize,
                                           const bool insertSpaces,
                                           const FormattingCallback &callback) {
        if (!isRunning()) {
            const auto empty = etabli::JsonDocument{};
            callback(empty.getRoot());
            return;
        }
        const auto uri = pathToURI(path);
        whenInitialized([this, uri, tabSize, insertSpaces, callback] {
            sendRequest(
                "textDocument/formatting",
                [&](const etabli::JsonValue &params) {
                    params.setObject("textDocument").set("uri", uri);
                    const auto options = params.setObject("options");
                    options.set("tabSize", tabSize);
                    options.set("insertSpaces", insertSpaces);
                },
                callback,
                true);
        });
    }

    std::map<std::string,
             int>
    LanguageClient::documentVersions() const {
        auto versions = std::map<std::string, int>{};
        for (const auto &[uri, document] : documents) {
            versions.emplace(uri, document.version);
        }
        return versions;
    }

    void LanguageClient::requestRename(const std::filesystem::path &path,
                                       const std::size_t line,
                                       const std::size_t column,
                                       const std::string &name,
                                       const RenameCallback &callback) {
        if (!isRunning()) {
            const auto empty = etabli::JsonDocument{};
            callback(empty.getRoot());
            return;
        }
        const auto uri = pathToURI(path);
        whenInitialized([this, uri, line, column, name, callback] {
            sendRequest(
                "textDocument/rename",
                [&](const etabli::JsonValue &params) {
                    params.setObject("textDocument").set("uri", uri);
                    const auto position = params.setObject("position");
                    position.set("line", line);
                    position.set("character", column);
                    params.set("newName", name);
                },
                callback,
                true);
        });
    }

    void LanguageClient::whenInitialized(const std::function<void()> &operation) {
        {
            auto lock = std::scoped_lock{deferredMutex};
            if (!initialized.load()) {
                deferred.push_back(operation);
                return;
            }
        }
        operation();
    }

    void LanguageClient::onInitialized(const etabli::JsonValue &result) {
        if (!result["capabilities"].isObject()) {
            connected = false;
            return;
        }
        signatureHelpSupported = result["capabilities"]["signatureHelpProvider"].isObject();
        const auto rename = result["capabilities"]["renameProvider"];
        renameSupported = rename.isObject() || rename.getBoolean();
        const auto sync = result["capabilities"]["textDocumentSync"];
        const auto change = sync.isObject() ? sync.getInteger("change", TEXT_SYNC_FULL)
                                            : sync.getInteger(TEXT_SYNC_FULL);
        incrementalSync = change == TEXT_SYNC_INCREMENTAL;
        const auto save = sync["save"];
        saveSupported = save.isObject() || save.getBoolean();
        saveIncludesText = save.getBoolean("includeText", false);
        sendNotification("initialized", nullptr);
        auto pending = std::vector<std::function<void()>>{};
        {
            auto lock = std::scoped_lock{deferredMutex};
            initialized = true;
            pending.swap(deferred);
        }
        for (const auto &operation : pending) {
            operation();
        }
    }

    void LanguageClient::send(const etabli::JsonDocument &message) {
        const auto content = message.dump(-1);
        auto frame = std::format("Content-Length: {}\r\n\r\n{}", content.size(), content);
        {
            auto lock = std::scoped_lock{outgoingMutex};
            if (stopping) {
                return;
            }
            outgoing.push_back(std::move(frame));
        }
        outgoingCondition.notify_one();
    }

    void LanguageClient::sendNotification(const std::string &method,
                                          const std::function<void(const etabli::JsonValue &)> &fillParams) {
        const auto message = etabli::JsonDocument{};
        const auto &root = message.getRoot();
        root.set("jsonrpc", "2.0");
        root.set("method", method);
        const auto &params = root.setObject("params");
        if (fillParams) {
            fillParams(params);
        }
        send(message);
    }

    void LanguageClient::sendRequest(const std::string &method,
                                     const std::function<void(const etabli::JsonValue &)> &fillParams,
                                     const ResponseHandler &onResponse,
                                     const bool deferResponse) {
        const auto id = nextRequestId++;
        if (onResponse) {
            auto lock = std::scoped_lock{handlersMutex};
            handlers[id] = {onResponse, deferResponse};
        }
        const auto message = etabli::JsonDocument{};
        const auto &root = message.getRoot();
        root.set("jsonrpc", "2.0");
        root.set("id", id);
        root.set("method", method);
        const auto &params = root.setObject("params");
        if (fillParams) {
            fillParams(params);
        }
        send(message);
    }

    void LanguageClient::writeLoop() {
        while (true) {
            auto frame = std::string{};
            {
                auto lock = std::unique_lock{outgoingMutex};
                outgoingCondition.wait(lock, [this] { return stopping || !outgoing.empty(); });
                if (outgoing.empty()) {
                    return;
                }
                frame = std::move(outgoing.front());
                outgoing.pop_front();
            }
            if (!process.write(frame.data(), frame.size())) {
                return;
            }
        }
    }

    void LanguageClient::readLoop() {
        auto buffer = std::string{};
        auto chunk = std::vector<char>(READ_BUFFER_SIZE);
        while (true) {
            const auto count = process.read(chunk.data(), chunk.size());
            if (count <= 0) {
                break;
            }
            buffer.append(chunk.data(), static_cast<std::size_t>(count));
            while (true) {
                const auto headerEnd = buffer.find(HEADER_SEPARATOR);
                if (headerEnd == std::string::npos) {
                    if (buffer.size() > READ_BUFFER_SIZE) {
                        connected = false;
                        return;
                    }
                    break;
                }
                auto length = std::size_t{0};
                auto position = std::size_t{0};
                while (position < headerEnd) {
                    const auto lineEnd = std::min(buffer.find("\r\n", position), headerEnd);
                    const auto separator = buffer.find(':', position);
                    if ((separator != std::string::npos) && (separator < lineEnd)) {
                        auto name = buffer.substr(position, separator - position);
                        std::ranges::transform(name, name.begin(), [](const unsigned char c) {
                            return static_cast<char>(std::tolower(c));
                        });
                        if (name == CONTENT_LENGTH) {
                            length = std::strtoul(buffer.c_str() + separator + 1, nullptr, 10);
                        }
                    }
                    position = lineEnd + 2;
                }
                const auto contentStart = headerEnd + HEADER_SEPARATOR.size();
                constexpr auto maxMessageSize = std::size_t{64} * 1024 * 1024;
                if (length == 0 || length > maxMessageSize) {
                    connected = false;
                    return;
                }
                if (buffer.size() - contentStart < length) {
                    break;
                }
                const auto content = buffer.substr(contentStart, length);
                buffer.erase(0, contentStart + length);
                dispatch(content);
            }
        }
        if (connected.exchange(false) && !shuttingDown) {
            etabli::Log::warning(
                std::vformat(etabli::_T("log_lsp_stopped"), std::make_format_args(description.language)));
        }
    }

    void LanguageClient::dispatch(const std::string &content) {
        auto document = etabli::JsonDocument{};
        try {
            document = etabli::JsonDocument::parse(content);
        } catch (const std::exception &e) {
            const auto reason = std::string{e.what()};
            etabli::Log::warning(std::vformat(etabli::_T("log_lsp_invalid_message"),
                                              std::make_format_args(description.language, reason)));
            return;
        }
        const auto &message = document.getRoot();
        if (message.contains("method")) {
            if (message.contains("id")) {
                onServerRequest(message);
            } else if (message.getString("method", {}) == "textDocument/publishDiagnostics") {
                const auto &params = message["params"];
                auto snapshot = DiagnosticSnapshot{};
                snapshot.version = static_cast<int>(params.getInteger("version", -1));
                if (!params["diagnostics"].isArray()) {
                    return;
                }
                for (const auto &entry : params["diagnostics"].getValues()) {
                    const auto &start = entry["range"]["start"];
                    const auto &end = entry["range"]["end"];
                    const auto line = start.getInteger("line", -1);
                    const auto column = start.getInteger("character", -1);
                    const auto endLine = end.getInteger("line", -1);
                    const auto endColumn = end.getInteger("character", -1);
                    const auto severity = static_cast<int>(entry.getInteger("severity", 1));
                    if (line < 0 || column < 0 || endLine < line || endColumn < 0 ||
                        (endLine == line && endColumn < column) || (severity != 1 && severity != 2)) {
                        continue;
                    }
                    snapshot.items.push_back({static_cast<std::size_t>(line),
                                              static_cast<std::size_t>(column),
                                              static_cast<std::size_t>(endLine),
                                              static_cast<std::size_t>(endColumn),
                                              severity,
                                              entry.getString("message", {})});
                }
                auto lock = std::scoped_lock{diagnosticsMutex};
                const auto uri = params.getString("uri", {});
                const auto found = diagnostics.find(uri);
                if (found == diagnostics.end() || found->second.version != snapshot.version ||
                    found->second.items != snapshot.items) {
                    snapshot.revision = ++diagnosticsRevision;
                    diagnostics[uri] = std::move(snapshot);
                }
            }
            return;
        }
        if (!message.contains("id")) {
            return;
        }
        const auto id = static_cast<int>(message["id"].getInteger(-1));
        auto handler = ResponseHandler{};
        auto deferResponse = false;
        {
            auto lock = std::scoped_lock{handlersMutex};
            if (const auto pending = handlers.find(id); pending != handlers.end()) {
                handler = pending->second.first;
                deferResponse = pending->second.second;
                handlers.erase(pending);
            }
        }
        if (message.contains("error")) {
            const auto reason = message["error"].getString("message", {});
            if (!reason.contains("document was modified")) {
                etabli::Log::warning(std::vformat(etabli::_T("log_lsp_server_error"),
                                                  std::make_format_args(description.language, reason)));
            }
            if (!deferResponse) {
                return;
            }
        }
        if (handler && deferResponse) {
            auto response = std::make_shared<etabli::JsonDocument>(std::move(document));
            deferCallback([handler, response] { handler(response->getRoot()["result"]); });
            return;
        }
        if (handler) {
            handler(message["result"]);
        }
    }

    void LanguageClient::onServerRequest(const etabli::JsonValue &message) {
        const auto response = etabli::JsonDocument{};
        const auto &root = response.getRoot();
        root.set("jsonrpc", "2.0");
        const auto id = message["id"];
        if (id.isString()) {
            root.set("id", id.getString());
        } else {
            root.set("id", id.getInteger(0));
        }
        if (message.getString("method", {}) == "workspace/configuration") {
            const auto &results = root.setArray("result");
            for (const auto &item : message["params"]["items"].getValues()) {
                if (description.workspaceConfiguration) {
                    description.workspaceConfiguration(item.getString("section", {}), results);
                } else {
                    results.addNull();
                }
            }
        } else if (message.getString("method", {}) == "workspace/applyEdit") {
            root.setObject("result").set("applied", false);
        } else {
            root.setNull("result");
        }
        send(response);
    }

    std::vector<CompletionItem> LanguageClient::parseCompletion(const etabli::JsonValue &value) {
        auto items = std::vector<CompletionItem>{};
        const auto &entries = value.isObject() ? value["items"] : value;
        if (!entries.isArray()) {
            return items;
        }
        const auto parseEdit = [](const etabli::JsonValue &edit) -> std::optional<CompletionTextEdit> {
            const auto &range = edit["range"].isObject() ? edit["range"] : edit["insert"];
            const auto startLine = range["start"].getInteger("line", -1);
            const auto startColumn = range["start"].getInteger("character", -1);
            const auto endLine = range["end"].getInteger("line", -1);
            const auto endColumn = range["end"].getInteger("character", -1);
            if (!edit["newText"].isString() || startLine < 0 || startColumn < 0 || endLine < startLine ||
                endColumn < 0 || (startLine == endLine && endColumn < startColumn)) {
                return std::nullopt;
            }
            return CompletionTextEdit{{static_cast<std::size_t>(startLine),
                                       static_cast<std::size_t>(startColumn),
                                       static_cast<std::size_t>(endLine),
                                       static_cast<std::size_t>(endColumn)},
                                      edit.getString("newText", {})};
        };
        for (const auto &entry : entries.getValues()) {
            if (!entry.isObject()) {
                continue;
            }
            auto item = CompletionItem{
                .label = trim(entry.getString("label", {})),
                .detail = entry.getString("detail", {}),
                .kind = static_cast<CompletionKind>(
                    entry.getInteger("kind", static_cast<std::int64_t>(CompletionKind::TEXT))),
            };
            if (item.label.empty()) {
                continue;
            }
            if (item.detail.empty()) {
                item.detail = entry["labelDetails"].getString("detail", {});
            }
            if (entry.getInteger("insertTextFormat", INSERT_TEXT_PLAIN) != INSERT_TEXT_PLAIN) {
                continue;
            }
            item.insertText = entry.getString("insertText", item.label);
            if (entry["textEdit"].isObject()) {
                item.textEdit = parseEdit(entry["textEdit"]);
                if (!item.textEdit) {
                    continue;
                }
            }
            const auto &additional = entry["additionalTextEdits"];
            if (additional.isArray()) {
                const auto edits = additional.getValues();
                for (const auto &edit : edits) {
                    if (auto parsed = parseEdit(edit)) {
                        item.additionalTextEdits.push_back(std::move(*parsed));
                    }
                }
                if (item.additionalTextEdits.size() != edits.size()) {
                    continue;
                }
            }
            items.push_back(std::move(item));
        }
        return items;
    }

    std::optional<SymbolLocation> LanguageClient::parseDefinition(const etabli::JsonValue &value) {
        const auto entry = value.isArray() ? value[std::size_t{0}] : value;
        if (!entry.isObject()) {
            return std::nullopt;
        }
        const auto uri = entry.contains("targetUri") ? entry.getString("targetUri", {}) : entry.getString("uri", {});
        if (uri.empty()) {
            return std::nullopt;
        }
        const auto range = entry.contains("targetSelectionRange") ? entry["targetSelectionRange"]
                           : entry.contains("targetRange")        ? entry["targetRange"]
                                                                  : entry["range"];
        const auto start = range["start"];
        auto path = uriToPath(uri);
        const auto line = start.getInteger("line", -1);
        const auto column = start.getInteger("character", -1);
        if (!path.is_absolute() || line < 0 || column < 0) {
            return std::nullopt;
        }
        return SymbolLocation{std::move(path), static_cast<std::size_t>(line), static_cast<std::size_t>(column)};
    }

    std::vector<DocumentSymbol> LanguageClient::parseSymbols(const etabli::JsonValue &value) {
        auto symbols = std::vector<DocumentSymbol>{};
        if (!value.isArray()) {
            return symbols;
        }
        for (const auto &entry : value.getValues()) {
            if (!entry.isObject()) {
                continue;
            }
            auto symbol = DocumentSymbol{
                .name = entry.getString("name", {}),
                .detail = entry.getString("detail", {}),
                .kind = static_cast<SymbolKind>(
                    entry.getInteger("kind", static_cast<std::int64_t>(SymbolKind::VARIABLE))),
            };
            const auto &range = entry.contains("selectionRange") ? entry["selectionRange"]
                                : entry.contains("range")        ? entry["range"]
                                                                 : entry["location"]["range"];
            if (range.isObject()) {
                const auto &start = range["start"];
                symbol.line = static_cast<std::size_t>(start.getInteger("line", 0));
                symbol.column = static_cast<std::size_t>(start.getInteger("character", 0));
            }
            const auto extent = entry.contains("range") ? entry["range"] : entry["location"]["range"];
            if (extent.isObject()) {
                const auto start = extent["start"];
                const auto end = extent["end"];
                const auto startLine = start.getInteger("line", -1);
                const auto startColumn = start.getInteger("character", -1);
                const auto endLine = end.getInteger("line", -1);
                const auto endColumn = end.getInteger("character", -1);
                if ((startLine >= 0) && (startColumn >= 0) && (endLine >= startLine) && (endColumn >= 0) &&
                    ((endLine > startLine) || (endColumn >= startColumn))) {
                    symbol.range = SymbolRange{static_cast<std::size_t>(startLine),
                                               static_cast<std::size_t>(startColumn),
                                               static_cast<std::size_t>(endLine),
                                               static_cast<std::size_t>(endColumn)};
                }
            }
            symbol.children = parseSymbols(entry["children"]);
            symbols.push_back(std::move(symbol));
        }
        return symbols;
    }

}
