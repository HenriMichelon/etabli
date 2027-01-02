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

export module etabli.app.file_operations;

import std;

export namespace etabli {
    std::error_code renameWithoutReplacement(
        const std::filesystem::path &source,
        const std::filesystem::path &target);
}

export namespace etabli {
    enum class TrashAction { RESTORE, DELETE_PERMANENTLY };

    struct TrashEntry {
        std::string name;
        std::string id;
        std::string deletionDate;
        std::function<void(TrashAction)> apply;
    };

    struct FileApplication {
        std::string label;
        std::function<void()> open;
    };

    struct FileApplicationIcon {
        std::string path;
        std::vector<char> png;
    };

    struct DefaultApplicationChoice {
        std::string label;
        bool recommended;
        FileApplicationIcon icon;
        std::function<void()> select;
    };

    struct FileAssociations {
        std::string typeLabel;
        std::string defaultLabel;
        FileApplicationIcon defaultIcon;
        std::vector<DefaultApplicationChoice> choices;
        std::function<void()> openSystemSettings;
        std::function<std::string(const std::string &)> setCustomCommand;
    };

    struct InstalledFileApplication {
        std::string id;
        std::string label;
    };

    inline constexpr auto WEB_APPLICATION = "x-scheme-handler/https";
    inline constexpr auto MAIL_APPLICATION = "x-scheme-handler/mailto";
    inline constexpr auto DIRECTORY_APPLICATION = "inode/directory";
    inline constexpr auto TERMINAL_APPLICATION = "etabli/terminal";

    std::vector<std::string> registeredFileTypes();
    std::vector<InstalledFileApplication> installedFileApplications(const std::string &type);
    std::string systemFileApplication(const std::string &type);
    std::string fileAssociationType(const std::filesystem::path &path);
    bool launchPreferredApplication(
        const std::string &type,
        const std::string &target);
    bool launchFileApplication(
        const std::string &type,
        const std::string &id,
        const std::string &target);
    void openTerminal();

    FileAssociations readFileAssociations(const std::filesystem::path &path);
    std::vector<FileApplication> listFileApplications(const std::filesystem::path &path);
    std::string fileDisplayName(const std::filesystem::path &path);
    std::string fileTypeDisplayName(const std::filesystem::path &path);
    void openFile(const std::filesystem::path &path);
    void openWebUrl(std::string_view url);
    std::vector<TrashEntry> listTrash(bool showHiddenFiles);
    void trashFile(const std::filesystem::path &path);
    void createFolder(
        const std::filesystem::path &directory,
        std::string_view name);
    void renameFile(
        const std::filesystem::path &source,
        std::string_view name);
    void transferFile(
        const std::filesystem::path &source,
        const std::filesystem::path &directory,
        bool move,
        bool replace);
}
