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

module etabli.edit.project;

import std;
import etabli.context;
import etabli.async_tasks_pool;
import etabli.deferred_actions;
import etabli.edit.project_preferences;
import etabli.edit.sources.text_search;
import etabli.edit.sources.lsp_types;
import etabli.edit.ui.dialog.search;
import etabli.event_manager;
import etabli.locale;
import etabli.types;
import etabli.edit.events;
import etabli.edit.ignore_rules;
import etabli.edit.sources.lsp_client;
import etabli.preferences_store;
import etabli.utils;

namespace etabli::edit {
    namespace {
        constexpr std::size_t MAX_FILES{20000};
        constexpr std::size_t MAX_RESULTS{100};

        std::string pathText(const std::filesystem::path &path) {
            const auto text = path.generic_u8string();
            return {text.begin(), text.end()};
        }

        bool within(
            const std::filesystem::path &path,
            const std::filesystem::path &root) {
            const auto relative = path.lexically_relative(root);
            return !root.empty() && !relative.empty() && *relative.begin() != "..";
        }

        bool isSearchPath(
            const std::filesystem::path &path,
            const std::filesystem::path &root,
            const IgnoreRules &ignores) {
            if (!within(path, root)) {
                return false;
            }
            const auto relative = path.lexically_relative(root);
            auto entry = relative;
            for (bool directory = false; !entry.empty(); directory = true, entry = entry.parent_path()) {
                if (pathText(entry.filename()).starts_with('.') || ignores.isIgnored(pathText(entry), directory)) {
                    return false;
                }
            }
            return true;
        }

        bool wordByte(const unsigned char c) { return std::isalnum(c) || c == '_' || c >= 0x80; }

        std::size_t match(
            const std::string &candidate,
            const std::string &term,
            std::size_t start,
            bool wholeWord) {
            for (auto position = candidate.find(term, start); position != std::string::npos;
                 position = candidate.find(term, position + 1)) {
                const auto end = position + term.size();
                if (!wholeWord || ((position == 0 || !wordByte(candidate[position - 1])) &&
                                   (end == candidate.size() || !wordByte(candidate[end])))) {
                    return position;
                }
            }
            return std::string::npos;
        }

        std::optional<int> score(
            const std::string &value,
            const std::string &term,
            const SearchProjectPreferences &options) {
            const auto candidate = options.matchCase ? value : to_lower(value);
            const auto position = match(candidate, term, 0, options.wholeWord);
            if (position == std::string::npos) {
                return {};
            }
            if (position == 0) {
                return candidate.size() == term.size() ? 0 : 1;
            }
            return std::string_view{"_:/.-"}.contains(candidate[position - 1]) ||
                           std::isupper(static_cast<unsigned char>(value[position]))
                       ? 2
                       : 3;
        }

        std::filesystem::path userData() {
            const PreferencesStore preferences{"etabli-edit", "preferences.json"};
            return preferences.getPath().parent_path();
        }

        std::vector<std::filesystem::path> collectFiles(
            const std::filesystem::path &root,
            const std::filesystem::path &directory,
            std::size_t limit,
            std::stop_token stop) {
            if (!within(directory, root)) {
                return {};
            }
            IgnoreRules ignores{root};
            std::vector<std::filesystem::path> files;
            std::error_code error;
            for (auto entry =
                     std::filesystem::recursive_directory_iterator{
                         directory,
                         std::filesystem::directory_options::skip_permission_denied,
                         error};
                 !error && entry != std::filesystem::recursive_directory_iterator{} && files.size() < limit &&
                 !stop.stop_requested();
                 entry.increment(error)) {
                std::error_code statusError;
                const auto status = entry->symlink_status(statusError);
                if (statusError) {
                    entry.disable_recursion_pending();
                    continue;
                }
                const auto folder = std::filesystem::is_directory(status);
                const auto relative = pathText(entry->path().lexically_relative(root));
                const auto name = pathText(entry->path().filename());
                if (name.starts_with('.') || ignores.isIgnored(relative, folder)) {
                    entry.disable_recursion_pending();
                } else if (std::filesystem::is_regular_file(status)) {
                    files.push_back(entry->path());
                }
            }
            std::ranges::sort(files);
            return files;
        }

        std::optional<std::string> readSearchFile(const std::filesystem::path &path) {
            std::ifstream input{path, std::ios::binary};
            if (!input) {
                return {};
            }
            std::string text{std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
            if (input.bad()) {
                return {};
            }
            return text;
        }

        std::string displayExcerpt(const std::string_view text) {
            constexpr std::size_t limit{180};
            auto end = std::min(text.size(), limit);
            while (!TextSearch::beginsCharacter(text, end)) {
                ++end;
            }
            std::string result;
            for (const auto c : text.substr(0, end)) {
                if (c == '\n') {
                    result += "\\n";
                } else if (c == '\t') {
                    result += "\\t";
                } else {
                    result += c;
                }
            }
            if (end < text.size()) {
                result += "…";
            }
            return result;
        }

        SearchDialog::Results searchText(
            const std::vector<std::filesystem::path> &files,
            const std::string &term,
            const SearchProjectPreferences &options,
            std::map<
                std::filesystem::path,
                TextSearchDocument> &buffers,
            const std::optional<std::string> &replacement,
            unique_id windowId,
            std::stop_token stop) {
            SearchDialog::Results results;
            bool truncated = false;
            std::set<std::filesystem::path> scanned;
            const TextSearch search{term, options.matchCase, options.wholeWord, options.regex};
            for (const auto &path : files) {
                if (stop.stop_requested() || truncated) {
                    break;
                }
                std::error_code error;
                const auto canonical = std::filesystem::canonical(path, error);
                if (error || !scanned.insert(canonical).second) {
                    continue;
                }
                auto document = std::make_shared<TextSearchDocument>();
                if (const auto found = buffers.find(canonical); found != buffers.end()) {
                    *document = std::move(found->second);
                } else {
                    document->path = canonical;
                }
                if (!document->revision || replacement) {
                    document->disk = readSearchFile(canonical);
                }
                if (!document->revision) {
                    if (!document->disk || std::ranges::any_of(*document->disk, [](const unsigned char c) {
                            return (c < 0x20 && c != '\t' && c != '\r' && c != '\n' && c != '\f') || c == 0x7F;
                        })) {
                        continue;
                    }
                    document->text = *document->disk;
                    constexpr std::string_view bom{"\xef\xbb\xbf"};
                    if (document->text.starts_with(bom)) {
                        document->text.erase(0, bom.size());
                    }
                    std::erase(document->text, '\r');
                }
                const auto text = std::string_view{document->text};
                std::size_t lineStart = 0;
                std::size_t lineNumber = 0;
                search.find(
                    text,
                    replacement,
                    [&](TextMatch match) {
                        if (results.size() == MAX_RESULTS) {
                            truncated = true;
                            return false;
                        }
                        for (auto newline = text.find('\n', lineStart); newline < match.offset;
                             newline = text.find('\n', lineStart)) {
                            lineStart = newline + 1;
                            ++lineNumber;
                        }
                        auto excerptStart = match.offset - std::min(match.offset - lineStart, std::size_t{40});
                        while (!TextSearch::beginsCharacter(text, excerptStart)) {
                            --excerptStart;
                        }
                        const auto end = match.offset + match.length;
                        const auto lineEnd = text.find('\n', end);
                        const auto excerpt = text.substr(excerptStart, lineEnd - excerptStart);
                        const SymbolLocation location{
                            canonical,
                            lineNumber,
                            LanguageClient::utf16Column(text.substr(lineStart, match.offset - lineStart))};
                        SearchDialog::Result entry{
                            std::format("{}:{}", pathText(path), lineNumber + 1),
                            displayExcerpt(excerpt),
                            [windowId, location] { ctx().events.pushFrom(windowId, NAVIGATE_SOURCE, location); }};
                        if (replacement) {
                            auto after = std::string{text.substr(excerptStart, match.offset - excerptStart)};
                            after += match.replacement;
                            after += text.substr(end, lineEnd - end);
                            entry.occurrence = TextSearchOccurrence{
                                document,
                                std::move(match),
                                entry.detail,
                                displayExcerpt(after)};
                        }
                        results.push_back(std::move(entry));
                        return true;
                    },
                    stop);
            }
            if (truncated) {
                results.push_back({.notice = _T("search_truncated")});
            }
            return results;
        }

        SearchDialog::Results searchFiles(
            const std::vector<std::filesystem::path> &files,
            const std::string &term,
            const SearchProjectPreferences &options,
            unique_id windowId) {
            std::vector<std::pair<int, std::filesystem::path>> ranked;
            for (const auto &path : files) {
                const auto nameScore = score(pathText(path.filename()), term, options);
                if (nameScore) {
                    ranked.emplace_back(*nameScore, path);
                } else if (const auto pathScore = score(pathText(path), term, options)) {
                    ranked.emplace_back(*pathScore + 4, path);
                }
            }
            std::ranges::sort(ranked);
            SearchDialog::Results results;
            for (const auto &[rank, path] : ranked | std::views::take(MAX_RESULTS)) {
                results.push_back({pathText(path.filename()), pathText(path), [windowId, path] {
                                       ctx().events.pushFrom(windowId, OPEN_SOURCE_FILE, path);
                                   }});
            }
            return results;
        }
    }

    void Project::search(
        SearchDialog::Kind kind,
        const std::string &query,
        const SearchProjectPreferences &options,
        const std::filesystem::path &scope,
        unique_id windowId,
        std::stop_token stop,
        std::map<
            std::filesystem::path,
            TextSearchDocument> buffers,
        std::optional<std::string> replacement,
        const SearchDialog::Reply &reply) const {
        ctx().asyncTasks.push([root = directory,
                               scope,
                               kind,
                               query,
                               options,
                               windowId,
                               stop,
                               reply,
                               buffers = std::move(buffers),
                               replacement = std::move(replacement)]() mutable {
            std::vector<std::filesystem::path> files;
            if (!scope.empty()) {
                files = collectFiles(root, scope, MAX_FILES + 1, stop);
            } else {
                if (options.searchApp) {
                    files = collectFiles(root, root, MAX_FILES + 1, stop);
                }
                if (options.searchUser) {
                    const auto user = userData();
                    for (auto &file : collectFiles(user, user, MAX_FILES + 1 - files.size(), stop)) {
                        if (!options.searchApp || !within(file, root)) {
                            files.push_back(std::move(file));
                        }
                    }
                }
            }
            if (stop.stop_requested()) {
                return;
            }
            const auto filesTruncated = files.size() > MAX_FILES;
            if (filesTruncated) {
                files.resize(MAX_FILES);
            }
            SearchDialog::Results results;
            try {
                if (kind == SearchDialog::Kind::TEXT) {
                    results = searchText(files, query, options, buffers, replacement, windowId, stop);
                    if (filesTruncated && (results.empty() || results.back().notice.empty())) {
                        results.push_back({.notice = _T("search_truncated")});
                    }
                } else {
                    results = searchFiles(files, options.matchCase ? query : to_lower(query), options, windowId);
                }
            } catch (const std::regex_error &error) {
                results = {
                    {.notice = _T(
                         error.code() == std::regex_constants::error_complexity ||
                                 error.code() == std::regex_constants::error_stack
                             ? "search_regex_limit"
                             : "source_search_invalid_regex")}};
            }
            if (!stop.stop_requested()) {
                ctx().defer.push([results = std::move(results), stop, reply] {
                    if (!stop.stop_requested()) {
                        reply(results);
                    }
                });
            }
        });
    }

    SearchDialog::Results Project::symbolResults(
        const std::vector<WorkspaceSymbol> &symbols,
        const std::string &query,
        const SearchProjectPreferences &options,
        unique_id windowId) const {
        const auto term = options.matchCase ? query : to_lower(query);
        const auto user = userData();
        const IgnoreRules projectIgnores{directory};
        const IgnoreRules userIgnores{user};
        std::vector<std::pair<int, const WorkspaceSymbol *>> ranked;
        std::set<std::tuple<std::filesystem::path, std::size_t, std::size_t, std::string>> seen;
        for (const auto &symbol : symbols) {
            const auto &location = symbol.location;
            const auto path = location.path.lexically_normal();
            const auto inProject = within(path, directory);
            const auto included = inProject ? options.searchApp && isSearchPath(path, directory, projectIgnores)
                                            : options.searchUser && isSearchPath(path, user, userIgnores);
            if (!included) {
                continue;
            }
            if (const auto rank = score(symbol.name, term, options);
                rank && seen.emplace(location.path, location.line, location.column, symbol.name).second) {
                ranked.emplace_back(*rank, &symbol);
            }
        }
        std::ranges::stable_sort(ranked, {}, [](const auto &entry) { return entry.first; });
        SearchDialog::Results results;
        for (const auto &[rank, symbol] : ranked | std::views::take(MAX_RESULTS)) {
            results.push_back(
                {symbol->name,
                 pathText(symbol->location.path),
                 [windowId, location = symbol->location] {
                     ctx().events.pushFrom(windowId, NAVIGATE_SOURCE, location);
                 },
                 symbol->container});
        }
        return results;
    }
}
