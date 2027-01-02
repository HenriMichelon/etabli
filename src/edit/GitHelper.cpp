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

module etabli.edit.git_helper;

import std;
import etabli.context;
import etabli.edit.sources.git_line_diff;
import etabli.locale;
import etabli.log;
import etabli.process_runner;

namespace etabli::edit {
    namespace {
        constexpr char GIT_DIFF[] = "git --no-pager diff --no-color --no-ext-diff --no-textconv ";
        constexpr char GIT_STATUS
            [] = "git --no-optional-locks -c core.quotePath=false status --porcelain=v1 --branch --untracked-files=all";
        constexpr char GIT_PUSH[] = "git push --recurse-submodules=no";
        constexpr char GIT_PULL[] = "git pull --recurse-submodules=no";
        constexpr char GIT_PREFIX[] = "git ";
        constexpr char GIT_ADD[] = "add";
        constexpr char GIT_COMMIT[] = "commit --only --file ";
        constexpr char GIT_RESTORE[] = "restore --source=HEAD --staged --worktree";
        constexpr char GIT_PATHSPEC_FILE[] = " --pathspec-from-file ";
        constexpr char GIT_PATHSPEC_NUL[] = " --pathspec-file-nul";
        constexpr char GIT_DIFF_UNTRACKED[] = "--no-index -- /dev/null ";
        constexpr char GIT_DIFF_HEAD[] = "HEAD -- ";

        std::shared_ptr<const std::filesystem::path> createTemporaryDirectory() {
            const auto base = std::filesystem::temp_directory_path();
            auto random = std::random_device{};
            for (int attempt = 0; attempt < 32; ++attempt) {
                const auto directory = base /
                                       ("etabli-git-" + std::to_string(random()) + "-" + std::to_string(random()));
                if (std::filesystem::create_directory(directory)) {
                    return {new std::filesystem::path{directory}, [](const std::filesystem::path *path) {
                                std::error_code error;
                                std::filesystem::remove_all(*path, error);
                                delete path;
                            }};
                }
            }
            throw std::runtime_error(_T("git_write_failed"));
        }
    }

    GitHelper::ChangeKind GitHelper::kind(const std::string &status) {
        if (status == "??" || status == "AA" || status == "DD" || status.find('U') != std::string::npos) {
            return ChangeKind::UNKNOWN;
        }
        if (status.find('D') != std::string::npos) {
            return ChangeKind::DELETED;
        }
        if (status.find_first_of("AC") != std::string::npos) {
            return ChangeKind::ADDED;
        }
        if (status.find_first_of("MTR") != std::string::npos) {
            return ChangeKind::MODIFIED;
        }
        return ChangeKind::UNKNOWN;
    }

    std::string GitHelper::displayLabel(const std::string &line) {
        auto status = line.substr(0, 2);
        std::erase(status, ' ');
        status.resize(2, ' ');
        return status + " " + line.substr(3);
    }

    std::string GitHelper::decodePath(const std::string &value) {
        if (value.empty() || value.front() != '"') {
            return value;
        }
        if (value.size() < 2 || value.back() != '"') {
            throw std::runtime_error(_T("message_invalid_git_path"));
        }
        std::string result;
        for (std::size_t i = 1; i + 1 < value.size(); ++i) {
            char c = value[i];
            if (c != '\\') {
                result += c;
                continue;
            }
            if (++i + 1 >= value.size()) {
                throw std::runtime_error(_T("message_invalid_git_path_escape"));
            }
            c = value[i];
            switch (c) {
            case 'a':
                result += '\a';
                break;
            case 'b':
                result += '\b';
                break;
            case 't':
                result += '\t';
                break;
            case 'n':
                result += '\n';
                break;
            case 'v':
                result += '\v';
                break;
            case 'f':
                result += '\f';
                break;
            case 'r':
                result += '\r';
                break;
            case '\\':
            case '"':
                result += c;
                break;
            default: {
                if (c < '0' || c > '7') {
                    throw std::runtime_error(_T("message_invalid_git_path_escape"));
                }
                auto byte = c - '0';
                for (int digit = 1; digit < 3 && i + 2 < value.size() && value[i + 1] >= '0' && value[i + 1] <= '7';
                     ++digit) {
                    byte = byte * 8 + value[++i] - '0';
                }
                result += static_cast<char>(byte);
            }
            }
        }
        return result;
    }

    GitHelper::Entry GitHelper::parse(const std::string &line) {
        if (line.size() < 4 || line[2] != ' ') {
            throw std::runtime_error(_T("message_invalid_git_status"));
        }
        Entry entry{line.substr(0, 2), {}, {}, displayLabel(line)};
        auto path = line.substr(3);
        if (entry.status.find_first_of("RC") != std::string::npos) {
            bool quoted = false;
            std::size_t separator = std::string::npos;
            for (std::size_t i = 0; i < path.size(); ++i) {
                if (quoted && path[i] == '\\') {
                    ++i;
                    continue;
                }
                if (path[i] == '"') {
                    quoted = !quoted;
                }
                if (!quoted && path.compare(i, 4, " -> ") == 0) {
                    separator = i;
                    break;
                }
            }
            if (separator == std::string::npos) {
                throw std::runtime_error(_T("message_invalid_git_rename"));
            }
            entry.originalPath = decodePath(path.substr(0, separator));
            path.erase(0, separator + 4);
        }
        entry.path = decodePath(path);
        return entry;
    }

    void GitHelper::sourceChanges(
        const std::filesystem::path &file,
        std::string text,
        std::size_t lineCount,
        std::function<void(std::vector<GitLineChange>)> complete) {
        const auto directory = file.parent_path();
        const auto filename = file.filename().generic_u8string();
        const auto name = std::string{filename.begin(), filename.end()};
        if (lineCount > 1 && text.ends_with('\n')) {
            --lineCount;
        }
        if (!text.empty() && !text.ends_with('\n')) {
            text += '\n';
        }
        const auto
            command = "git --no-optional-locks -c core.quotePath=false -c core.fsmonitor=false status --porcelain=v1 "
                      "--untracked-files=all -- " +
                      quoteArgument(":(literal)" + name);
        run(directory,
            command,
            [this, directory, name, text = std::move(text), lineCount, complete = std::move(complete)](
                const Result &status) mutable {
                if (status.code != 0) {
                    complete({});
                    return;
                }
                auto revision = "HEAD:./" + name;
                if (!status.output.empty()) {
                    try {
                        const auto entry = parse(status.output.substr(0, status.output.find('\n')));
                        if (entry.status == "??") {
                            complete(std::vector<GitLineChange>(lineCount, GitLineChange::UNTRACKED));
                            return;
                        }
                        if (!entry.originalPath.empty()) {
                            revision = "HEAD:" + entry.originalPath;
                        } else if (kind(entry.status) == ChangeKind::ADDED) {
                            complete(std::vector<GitLineChange>(lineCount, GitLineChange::ADDED));
                            return;
                        }
                    } catch (const std::exception &) {
                        complete({});
                        return;
                    }
                }
                run(directory,
                    "git --no-pager show " + quoteArgument(revision),
                    [this, text = std::move(text), lineCount, complete = std::move(complete)](Result base) mutable {
                        if (base.code != 0 || base.output.contains('\0')) {
                            complete({});
                            return;
                        }
                        if (base.output.starts_with("\xef\xbb\xbf")) {
                            base.output.erase(0, 3);
                        }
                        std::erase(base.output, '\r');
                        if (base.output == text) {
                            complete(std::vector<GitLineChange>(lineCount));
                            return;
                        }
                        auto temporary = std::shared_ptr<const std::filesystem::path>{};
                        try {
                            temporary = createTemporaryDirectory();
                            writeFile(*temporary / "base", base.output);
                            writeFile(*temporary / "current", text);
                        } catch (const std::exception &) {
                            complete({});
                            return;
                        }
                        const auto directory = *temporary;
                        run(
                            directory,
                            std::string{GIT_DIFF} + "--no-index --text --unified=0 -- base current",
                            [lineCount, complete = std::move(complete)](const Result &diff) {
                                if (diff.code == 0 || diff.code == 1) {
                                    complete(gitLineChanges(diff.output, lineCount));
                                } else {
                                    complete({});
                                }
                            },
                            std::move(temporary));
                    });
            });
    }

    void GitHelper::cancel() {
        request.reset();
        process.reset();
    }

    void GitHelper::run(
        const std::filesystem::path &directory,
        const std::string &command,
        Completion complete,
        std::shared_ptr<const std::filesystem::path> temporary) {
        cancel();
        request = std::make_shared<int>();
        const auto active = std::weak_ptr{request};
        auto result = std::make_shared<Result>();
        auto finish = std::make_shared<Completion>(std::move(complete));
        auto &defer = ctx().defer;
        try {
            if (logCommands) {
                Log::debug(command);
            }
            process = std::make_unique<ProcessRunner>(
                command,
                directory,
                [result](const ProcessStreamType stream, const std::string &line) {
                    auto &output = stream == ProcessStreamType::STDOUT ? result->output : result->error;
                    output.append(line).push_back('\n');
                },
                [active, result, finish, temporary = std::move(temporary), &defer](const int code) mutable {
                    result->code = code;
                    defer.push([active, result, finish, temporary = std::move(temporary)]() mutable {
                        if (!active.expired()) {
                            (*finish)(std::move(*result));
                        }
                        temporary.reset();
                    });
                });
        } catch (const std::exception &error) {
            result->error = error.what();
            defer.push([active, result, finish] {
                if (!active.expired()) {
                    (*finish)(std::move(*result));
                }
            });
        }
    }

    void GitHelper::discover(
        const std::filesystem::path &directory,
        std::function<void(
            std::vector<std::filesystem::path>,
            Result)> complete) {
        run(directory,
            "git rev-parse --show-toplevel",
            [this, directory, complete = std::move(complete)](Result result) {
                if (result.code != 0 || result.output.empty()) {
                    complete({}, std::move(result));
                    return;
                }
                result.output.pop_back();
                auto root = std::filesystem::u8path(result.output);
                std::error_code error;
                if (!std::filesystem::equivalent(directory, root, error)) {
                    complete({}, Result{.error = _T("git_not_repository")});
                    return;
                }
                const auto roots = std::make_shared<std::vector<std::filesystem::path>>();
                roots->push_back(std::move(root));
                discoverSubmodules(roots, 0, std::move(complete));
            });
    }

    void GitHelper::discoverSubmodules(
        const std::shared_ptr<std::vector<std::filesystem::path>> &roots,
        const std::size_t index,
        std::function<void(
            std::vector<std::filesystem::path>,
            Result)> complete) {
        if (index == roots->size()) {
            complete(std::move(*roots), Result{.code = 0});
            return;
        }
        run((*roots)[index],
            "git -c core.quotePath=true ls-files --stage",
            [this, roots, index, complete = std::move(complete)](Result result) {
                if (result.code != 0) {
                    complete(std::move(*roots), std::move(result));
                    return;
                }
                try {
                    auto stream = std::istringstream{std::move(result.output)};
                    for (std::string line; std::getline(stream, line);) {
                        if (!line.starts_with("160000 ") || !line.contains('\t')) {
                            continue;
                        }
                        const auto path = (*roots)[index] /
                                          std::filesystem::u8path(decodePath(line.substr(line.find('\t') + 1)));
                        std::error_code error;
                        if (std::filesystem::exists(path / ".git", error) &&
                            std::ranges::find(*roots, path) == roots->end()) {
                            roots->push_back(path);
                        }
                    }
                } catch (const std::exception &error) {
                    complete(std::move(*roots), Result{.error = error.what()});
                    return;
                }
                discoverSubmodules(roots, index + 1, std::move(complete));
            });
    }

    void GitHelper::status(
        const std::filesystem::path &root,
        StatusCompletion complete) {
        run(root, GIT_STATUS, [root, complete = std::move(complete)](Result result) {
            auto repository = Repository{.root = root};
            if (result.code == 0) {
                try {
                    auto stream = std::istringstream{std::move(result.output)};
                    for (std::string line; std::getline(stream, line);) {
                        if (line.starts_with("## ")) {
                            repository.branch = line.substr(3);
                            const auto ahead = line.rfind("[ahead ");
                            if (ahead != std::string::npos) {
                                std::from_chars(line.data() + ahead + 7, line.data() + line.size(), repository.ahead);
                            }
                            if (const auto tracking = repository.branch.rfind(" ["); tracking != std::string::npos) {
                                repository.branch.resize(tracking);
                            }
                        } else if (!line.empty()) {
                            repository.entries.push_back(parse(line));
                        }
                    }
                } catch (const std::exception &error) {
                    repository.entries.clear();
                    result = {.error = error.what()};
                }
            }
            complete(std::move(repository), std::move(result));
        });
    }

    std::string GitHelper::quoteArgument(const std::string &value) {
        std::string result{"\""};
#ifdef _WIN32
        std::size_t slashes = 0;
        for (const char c : value) {
            if (c == '\\') {
                ++slashes;
                continue;
            }
            result.append(c == '"' ? slashes * 2 + 1 : slashes, '\\');
            result.push_back(c);
            slashes = 0;
        }
        result.append(slashes * 2, '\\');
#else
        for (const char c : value) {
            if (c == '\\' || c == '"') {
                result.push_back('\\');
            }
            result.push_back(c);
        }
#endif
        return result + '"';
    }

    void GitHelper::listTags(
        const std::filesystem::path &root,
        Completion complete) {
        run(root, "git for-each-ref --sort=refname --format=\"%(refname:strip=2)\" refs/tags/", std::move(complete));
    }

    void GitHelper::createTag(
        const std::filesystem::path &root,
        const std::string &name,
        Completion complete) {
        run(root, "git -c tag.gpgSign=false tag -- " + quoteArgument(name) + " HEAD", std::move(complete));
    }

    void GitHelper::findPushRemote(
        const std::filesystem::path &root,
        const std::string &branch,
        Completion complete) {
        run(root,
            "git config --get-regexp \"^(remote[.]pushdefault|branch[.].*[.](pushremote|remote))$\"",
            [this, root, branch, complete = std::move(complete)](Result result) mutable {
                if (result.code != 0 && result.code != 1) {
                    complete(std::move(result));
                    return;
                }
                std::map<std::string, std::string> values;
                std::istringstream lines{result.output};
                for (std::string line; std::getline(lines, line);) {
                    if (const auto split = line.find(' '); split != std::string::npos) {
                        values.insert_or_assign(line.substr(0, split), line.substr(split + 1));
                    }
                }
                const auto branchKey = "branch." + branch;
                const auto branchPushRemote = branch.empty() ? std::string{} : values[branchKey + ".pushremote"];
                const auto pushDefault = values["remote.pushdefault"];
                const auto branchRemote = branch.empty() ? std::string{} : values[branchKey + ".remote"];
                for (const auto &remote : {branchPushRemote, pushDefault, branchRemote}) {
                    if (!remote.empty()) {
                        complete(Result{.code = 0, .output = remote});
                        return;
                    }
                }
                run(root, "git remote", [complete = std::move(complete)](Result remotes) {
                    if (remotes.code == 0) {
                        std::istringstream lines{remotes.output};
                        std::string first, second;
                        remotes.output = std::getline(lines, first) && !std::getline(lines, second) ? first : "origin";
                    }
                    complete(std::move(remotes));
                });
            });
    }

    void GitHelper::pushTag(
        const std::filesystem::path &root,
        const std::string &name,
        Completion complete) {
        run(root,
            "git symbolic-ref --quiet HEAD",
            [this, root, name, complete = std::move(complete)](Result head) mutable {
                if (head.code != 0 && head.code != 1) {
                    complete(std::move(head));
                    return;
                }
                constexpr std::string_view prefix = "refs/heads/";
                std::string branch;
                if (head.code == 0 && head.output.starts_with(prefix)) {
                    branch = head.output.substr(prefix.size(), head.output.find('\n') - prefix.size());
                }
                findPushRemote(root, branch, [this, root, name, complete = std::move(complete)](Result remote) mutable {
                    if (remote.code != 0) {
                        complete(std::move(remote));
                        return;
                    }
                    const auto ref = "refs/tags/" + name;
                    run(root,
                        "git push --no-follow-tags --recurse-submodules=no -- " + quoteArgument(remote.output) + " " +
                            quoteArgument(ref + ":" + ref),
                        std::move(complete));
                });
            });
    }

    void GitHelper::diff(
        const std::filesystem::path &root,
        const Entry &entry,
        Completion complete) {
        auto command = std::string{GIT_DIFF};
        std::error_code error;
        const bool compareWithEmpty = (entry.status == "??" || entry.status[0] == 'A') &&
                                      std::filesystem::exists(root / std::filesystem::u8path(entry.path), error);
        if (compareWithEmpty) {
#ifdef _WIN32
            command += "--no-index -- NUL ";
#else
            command += GIT_DIFF_UNTRACKED;
#endif
            command += quoteArgument(entry.path);
        } else if (entry.status[0] == 'A') {
            command += "--cached -- " + quoteArgument(":(top,literal)" + entry.path);
        } else {
            command += GIT_DIFF_HEAD + quoteArgument(":(top,literal)" + entry.path);
            if (!entry.originalPath.empty()) {
                command += " " + quoteArgument(":(top,literal)" + entry.originalPath);
            }
        }
        run(root, command, [compareWithEmpty, complete = std::move(complete)](Result result) {
            if (compareWithEmpty && result.code == 1) {
                result.code = 0;
            }
            complete(std::move(result));
        });
    }

    bool GitHelper::canAct(
        const Action action,
        const Entry &entry) {
        if (action == Action::ADD) {
            return entry.status == "??" || entry.status[1] != ' ';
        }
        return entry.status != "??";
    }

    std::string GitHelper::pathspecs(
        const Action action,
        const std::vector<Entry> &entries) {
        std::set<std::string> paths;
        for (const auto &entry : entries) {
            if (!canAct(action, entry)) {
                continue;
            }
            paths.insert(entry.path);
            if (!entry.originalPath.empty() && entry.status.contains('R') &&
                (action != Action::ADD || entry.status[0] != 'R')) {
                paths.insert(entry.originalPath);
            }
        }
        std::string result;
        for (const auto &path : paths) {
            result += ":(top,literal)" + path;
            result.push_back('\0');
        }
        return result;
    }

    std::string GitHelper::writeFile(
        const std::filesystem::path &path,
        const std::string &content) {
        auto stream = std::ofstream{path, std::ios::binary};
        stream.write(content.data(), static_cast<std::streamsize>(content.size()));
        stream.close();
        if (!stream) {
            throw std::runtime_error(_T("git_write_failed"));
        }
        const auto utf8 = path.generic_u8string();
        return quoteArgument(std::string{utf8.begin(), utf8.end()});
    }

    void GitHelper::act(
        const std::filesystem::path &root,
        const Action action,
        const std::vector<Entry> &entries,
        const std::string &message,
        Completion complete) {
        if (action == Action::PULL || action == Action::PUSH) {
            run(root, action == Action::PULL ? GIT_PULL : GIT_PUSH, std::move(complete));
            return;
        }
        std::shared_ptr<const std::filesystem::path> temporary;
        std::string command;
        try {
            const auto paths = pathspecs(action, entries);
            if (paths.empty()) {
                complete(Result{.error = _T("git_selection_required")});
                return;
            }
            temporary = createTemporaryDirectory();
            const auto &directory = *temporary;
            command = GIT_PREFIX;
            switch (action) {
            case Action::ADD:
                command += GIT_ADD;
                break;
            case Action::COMMIT:
                command += GIT_COMMIT + writeFile(directory / "message", message);
                break;
            case Action::RESTORE:
                command += GIT_RESTORE;
                break;
            default:
                std::unreachable();
            }
            command += GIT_PATHSPEC_FILE + writeFile(directory / "paths", paths) + GIT_PATHSPEC_NUL;
        } catch (const std::exception &error) {
            complete(Result{.error = error.what()});
            return;
        }
        run(root, command, std::move(complete), std::move(temporary));
    }

    std::string GitHelper::ignore(
        const std::filesystem::path &root,
        const Entry &entry) {
        if (entry.path.find_first_of("\r\n") != std::string::npos) {
            return _T("git_ignore_invalid_path");
        }
        const auto file = root / ".gitignore";
        bool needsNewline = false;
        if (auto input = std::ifstream{file, std::ios::binary | std::ios::ate}; input && input.tellg() > 0) {
            input.seekg(-1, std::ios::end);
            needsNewline = input.get() != '\n';
        }
        auto output = std::ofstream{file, std::ios::binary | std::ios::app};
        if (needsNewline) {
            output << '\n';
        }
        output << '/';
        for (const char c : entry.path) {
            if (std::string_view{"\\*?[] "}.contains(c)) {
                output << '\\';
            }
            output << c;
        }
        output << '\n';
        output.close();
        return output ? std::string{} : _T("git_write_failed");
    }

}
