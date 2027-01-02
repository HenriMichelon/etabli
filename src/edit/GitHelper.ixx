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

export module etabli.edit.git_helper;

import std;
import etabli.edit.sources.git_line_diff;
import etabli.process_runner;

export namespace etabli::edit {

    class GitHelper {
    public:
        enum class Action { ADD, COMMIT, RESTORE, PULL, PUSH };
        enum class ChangeKind { MODIFIED, ADDED, DELETED, UNKNOWN };

        struct Entry {
            std::string status;
            std::string path;
            std::string originalPath;
            std::string label;
        };

        struct Repository {
            std::filesystem::path root;
            std::string branch;
            std::size_t ahead{};
            std::vector<Entry> entries;
        };

        struct Result {
            int code{-1};
            std::string output;
            std::string error;
        };

        using Completion = std::function<void(Result)>;
        using StatusCompletion = std::function<void(Repository, Result)>;

        void setCommandLogging(bool enabled) { logCommands = enabled; }

        void cancel();
        void discover(
            const std::filesystem::path &directory,
            std::function<void(
                std::vector<std::filesystem::path>,
                Result)> complete);
        void status(
            const std::filesystem::path &root,
            StatusCompletion complete);
        void listTags(
            const std::filesystem::path &root,
            Completion complete);
        void createTag(
            const std::filesystem::path &root,
            const std::string &name,
            Completion complete);
        void pushTag(
            const std::filesystem::path &root,
            const std::string &name,
            Completion complete);
        void diff(
            const std::filesystem::path &root,
            const Entry &entry,
            Completion complete);
        void sourceChanges(
            const std::filesystem::path &file,
            std::string text,
            std::size_t lineCount,
            std::function<void(std::vector<GitLineChange>)> complete);
        void act(
            const std::filesystem::path &root,
            Action action,
            const std::vector<Entry> &entries,
            const std::string &message,
            Completion complete);

        static ChangeKind kind(const std::string &status);
        static bool canAct(
            Action action,
            const Entry &entry);
        static std::string ignore(
            const std::filesystem::path &root,
            const Entry &entry);

    private:
        bool logCommands{};
        std::shared_ptr<int> request;
        std::unique_ptr<ProcessRunner> process;

        void run(
            const std::filesystem::path &directory,
            const std::string &command,
            Completion complete,
            std::shared_ptr<const std::filesystem::path> temporary = {});
        void findPushRemote(
            const std::filesystem::path &root,
            const std::string &branch,
            Completion complete);
        void discoverSubmodules(
            const std::shared_ptr<std::vector<std::filesystem::path>> &roots,
            std::size_t index,
            std::function<void(
                std::vector<std::filesystem::path>,
                Result)> complete);

        static std::string quoteArgument(const std::string &value);
        static std::string displayLabel(const std::string &line);
        static std::string decodePath(const std::string &value);
        static Entry parse(const std::string &line);
        static std::string pathspecs(
            Action action,
            const std::vector<Entry> &entries);
        static std::string writeFile(
            const std::filesystem::path &path,
            const std::string &content);
    };

}
