module etabli.edit.project;

import etabli.context;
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

        SearchDialog::Results searchText(
            const std::vector<std::filesystem::path> &files,
            const std::string &term,
            const SearchProjectPreferences &options,
            unique_id windowId,
            std::stop_token stop) {
            constexpr std::size_t excerptLength{180};
            const auto continuation = [](const unsigned char c) { return (c & 0xC0) == 0x80; };
            SearchDialog::Results results;
            for (const auto &path : files) {
                if (stop.stop_requested() || results.size() == MAX_RESULTS) {
                    break;
                }
                std::ifstream input{path, std::ios::binary};
                SearchDialog::Results matches;
                std::size_t lineNumber{};
                for (std::string line; !stop.stop_requested() && std::getline(input, line); ++lineNumber) {
                    if (std::ranges::any_of(line, [](const unsigned char c) {
                            return (c < 0x20 && c != '\t' && c != '\r' && c != '\f') || c == 0x7F;
                        })) {
                        matches.clear();
                        break;
                    }
                    if (results.size() + matches.size() == MAX_RESULTS) {
                        continue;
                    }
                    if (line.ends_with('\r')) {
                        line.pop_back();
                    }
                    const auto haystack = options.matchCase ? line : to_lower(line);
                    for (auto from = match(haystack, term, 0, options.wholeWord); from != std::string::npos;
                         from = match(haystack, term, from + term.size(), options.wholeWord)) {
                        const auto to = from + term.size();
                        if (continuation(line[from]) || (to < line.size() && continuation(line[to]))) {
                            continue;
                        }
                        auto start = from > 40 ? from - 40 : 0;
                        auto end = std::min(start + excerptLength, line.size());
                        while (start && continuation(line[start])) {
                            --start;
                        }
                        while (end < line.size() && continuation(line[end])) {
                            ++end;
                        }
                        const SymbolLocation location{
                            path,
                            lineNumber,
                            LanguageClient::utf16Column(std::string_view{line}.substr(0, from))};
                        matches.push_back(
                            {std::format("{}:{}", pathText(path), lineNumber + 1),
                             line.substr(start, end - start),
                             [windowId, location] { ctx().events.pushFrom(windowId, NAVIGATE_SOURCE, location); }});
                        if (results.size() + matches.size() == MAX_RESULTS) {
                            break;
                        }
                    }
                }
                if (!input.bad()) {
                    results.insert(
                        results.end(),
                        std::make_move_iterator(matches.begin()),
                        std::make_move_iterator(matches.end()));
                }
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
        const SearchDialog::Reply &reply) const {
        ctx().asyncTasks.push([root = directory, scope, kind, query, options, windowId, stop, reply] {
            std::vector<std::filesystem::path> files;
            if (!scope.empty()) {
                files = collectFiles(root, scope, MAX_FILES, stop);
            } else {
                if (options.searchApp) {
                    files = collectFiles(root, root, MAX_FILES, stop);
                }
                if (options.searchUser) {
                    const auto user = userData();
                    for (auto &file : collectFiles(user, user, MAX_FILES - files.size(), stop)) {
                        if (!options.searchApp || !within(file, root)) {
                            files.push_back(std::move(file));
                        }
                    }
                }
            }
            if (stop.stop_requested()) {
                return;
            }
            const auto term = options.matchCase ? query : to_lower(query);
            auto results = kind == SearchDialog::Kind::TEXT ? searchText(files, term, options, windowId, stop)
                                                            : searchFiles(files, term, options, windowId);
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
