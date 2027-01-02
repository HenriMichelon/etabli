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

module;

#if defined(_WIN32)
#include <windows.h>
#undef ERROR
#else
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>
#endif

module etabli.edit.file_actions;

import std;
import etabli.context;
import etabli.edit.events;
import etabli.edit.local_history;
import etabli.event_manager;
import etabli.signal_manager;
import etabli.event_subscriptions;
import etabli.types;
import etabli.ui.core;
import etabli.locale;
import etabli.log;
import etabli.native_window;
import etabli.ui.confirm_dialog;
import etabli.ui.text_input_dialog;

namespace etabli::edit {
    namespace {
        void reportError(const std::error_code &error) {
            if (error) {
                ctx().events.push(LOG_MESSAGE, {LogLevel::ERROR, _T("file_action_failed") + error.message()});
            }
        }

        void createFile(
            const std::filesystem::path &path,
            std::error_code &error) {
#if defined(_WIN32)
            const auto
                file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
            if (file == INVALID_HANDLE_VALUE || !CloseHandle(file)) {
                error.assign(static_cast<int>(GetLastError()), std::system_category());
            }
#else
            const auto file = open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
            if (file == -1 || close(file) == -1) {
                error.assign(errno, std::generic_category());
            }
#endif
        }

        void renameFile(
            const std::filesystem::path &from,
            const std::filesystem::path &to,
            std::error_code &error) {
#if defined(_WIN32)
            if (!MoveFileExW(from.c_str(), to.c_str(), 0)) {
                error.assign(static_cast<int>(GetLastError()), std::system_category());
            }
#else
            if (renameat2(AT_FDCWD, from.c_str(), AT_FDCWD, to.c_str(), RENAME_NOREPLACE) == -1) {
                error.assign(errno, std::generic_category());
            }
#endif
        }

        bool isWithin(
            const std::filesystem::path &path,
            const std::filesystem::path &directory) {
            const auto relative = path.lexically_relative(directory);
            return !relative.empty() && *relative.begin() != "..";
        }

        std::set<std::filesystem::path> moveFiles(
            const std::filesystem::path &root,
            const FileActionRequest &request) {
            if (root.empty() || !isWithin(request.path, root)) {
                reportError(std::make_error_code(std::errc::invalid_argument));
                return {};
            }
            std::error_code error;
            const auto project = std::filesystem::canonical(root, error);
            if (error) {
                reportError(error);
                return {};
            }
            const auto directory = std::filesystem::canonical(request.path, error);
            if (error || !isWithin(directory, project)) {
                reportError(error ? error : std::make_error_code(std::errc::invalid_argument));
                return {};
            }
            std::set<std::filesystem::path> destinations;
            std::vector<std::pair<std::filesystem::path, std::filesystem::path>> moves;
            for (const auto &source : request.selection) {
                if (source == root || !isWithin(source, root)) {
                    reportError(std::make_error_code(std::errc::invalid_argument));
                    return {};
                }
                const auto parent = std::filesystem::canonical(source.parent_path(), error);
                const auto from = parent / source.filename();
                if (error || !isWithin(parent, project) || isWithin(directory, from)) {
                    reportError(error ? error : std::make_error_code(std::errc::invalid_argument));
                    return {};
                }
                if (parent == directory) {
                    continue;
                }
                const auto destination = directory / source.filename();
                const auto status = std::filesystem::symlink_status(destination, error);
                if (status.type() != std::filesystem::file_type::not_found ||
                    !destinations.insert(destination).second) {
                    reportError(error ? error : std::make_error_code(std::errc::file_exists));
                    return {};
                }
                moves.emplace_back(source, from);
            }

            std::set<std::filesystem::path> changed;
            for (const auto &[source, from] : moves) {
                error.clear();
                renameFile(from, directory / source.filename(), error);
                if (error) {
                    reportError(error);
                    continue;
                }
                const auto destination = request.path / source.filename();
                LocalHistory::record(root, destination, LocalHistoryAction::RENAMED, source);
                changed.insert(source.parent_path());
                changed.insert(request.path);
            }
            return changed;
        }
    }

    FileActions::FileActions(ui::Window &owner) : owner{owner} {
        subscriptions.subscribe(FILE_ACTION_REQUESTED, [this](const auto &event) {
            if (event.windowId != this->owner.getNativeWindow().id) {
                return;
            }
            const auto &request = event.payload;
            switch (request.action) {
            case FileAction::CREATE_HTTP_REQUEST: {
                bool supported{};
                ctx().signals.fire(QUERY_REST_SUPPORT, {event.windowId, supported});
                if (supported) {
                    requestName(request);
                }
                break;
            }
            case FileAction::CREATE_DIRECTORY:
            case FileAction::CREATE_FILE:
            case FileAction::RENAME:
                requestName(request);
                break;
            case FileAction::MOVE:
                if (auto changed = moveFiles(projectRoot, request); !changed.empty()) {
                    ctx().events.pushFrom(event.windowId, FILES_MOVED, std::move(changed));
                }
                break;
            case FileAction::REMOVE:
                confirmRemoval(request.selection);
                break;
            case FileAction::DUPLICATE:
                duplicateFile(request.path);
                break;
            case FileAction::HISTORY:
                if (LocalHistory::contains(projectRoot, request.path)) {
                    ctx().events.pushFrom(event.windowId, OPEN_LOCAL_HISTORY, request.path);
                }
                break;
            }
        });
    }

    void FileActions::setProjectRoot(const std::filesystem::path &root) { projectRoot = root; }

    void FileActions::requestName(const FileActionRequest &request) const {
        const auto rename = request.action == FileAction::RENAME;
        const auto http = request.action == FileAction::CREATE_HTTP_REQUEST;
        const auto title = http                                             ? _T("rest_new_request")
                           : rename                                         ? _T("file_treeview_menu_rename")
                           : request.action == FileAction::CREATE_DIRECTORY ? _T("file_action_new_directory")
                                                                            : _T("file_action_new_file");
        const auto dialog = std::make_shared<ui::TextInputDialog>(
            title,
            std::vector<std::string>{rename ? title : _T("file_action_create"), _T("dialog_cancel")},
            [request, rename, http, root = projectRoot, windowId = owner.getNativeWindow().id](
                const std::string &name) -> std::string {
                if (name.find_first_not_of(" \t\r\n") == std::string::npos || name.find('\0') != std::string::npos) {
                    return _T("file_action_invalid_name");
                }
#if defined(_WIN32)
                if (name.find_first_of("<>:\"|?*") != std::string::npos || name.back() == '.' || name.back() == ' ') {
                    return _T("file_action_invalid_name");
                }
#endif
                auto filename = std::filesystem::path{std::u8string{name.begin(), name.end()}};
                if (filename.has_root_path() || filename != filename.filename() || filename == "." ||
                    filename == "..") {
                    return _T("file_action_invalid_name");
                }
                if (http && filename.extension() != ".http") {
                    filename += ".http";
                }
                const auto destination = (rename ? request.path.parent_path() : request.path) / filename;
                std::error_code error;
                if (rename) {
                    if (filename.native() == request.path.filename().native()) {
                        return {};
                    }
                    renameFile(request.path, destination, error);
                } else if (request.action == FileAction::CREATE_DIRECTORY) {
                    if (!std::filesystem::create_directory(destination, error) && !error) {
                        error = std::make_error_code(std::errc::file_exists);
                    }
                } else {
                    createFile(destination, error);
                }
                if (!error) {
                    const auto action = rename ? LocalHistoryAction::RENAMED : LocalHistoryAction::CREATED;
                    LocalHistory::record(root, destination, action, rename ? request.path : std::filesystem::path{});
                    if (http) {
                        ctx().events.pushFrom(windowId, OPEN_SOURCE_FILE, destination);
                    }
                }
                return error ? _T("file_action_failed") + error.message() : std::string{};
            });
        if (rename) {
            const auto name = request.path.filename().u8string();
            dialog->setText({name.begin(), name.end()});
        }
        dialog->add(owner);
        dialog->show();
    }

    void FileActions::confirmRemoval(const std::vector<std::filesystem::path> &selection) const {
        if (selection.empty()) {
            return;
        }
        const auto count = selection.size();
        const auto dialog = std::make_shared<ui::ConfirmDialog>(
            _T("file_treeview_menu_remove"),
            std::vformat(_T("file_action_confirm_remove"), std::make_format_args(count)),
            std::vector<std::string>{_T("file_treeview_menu_remove"), _T("dialog_cancel")},
            [selection, root = projectRoot](const int32 button) {
                if (button == ui::ConfirmDialog::BUTTON_CONFIRM) {
                    for (const auto &path : selection) {
                        std::error_code error;
                        LocalHistory::remove(root, path, error);
                        reportError(error);
                    }
                }
            });
        dialog->add(owner);
        dialog->show();
    }

    void FileActions::duplicateFile(const std::filesystem::path &path) const {
        const auto stem = path.stem().u8string();
        const auto extension = path.extension().u8string();
        for (std::size_t suffix = 1;; ++suffix) {
            const auto number = std::to_string(suffix);
            const auto name = stem + u8"_" + std::u8string{number.begin(), number.end()} + extension;
            const auto destination = path.parent_path() / std::filesystem::path{name};
            std::error_code error;
            if (std::filesystem::copy_file(path, destination, std::filesystem::copy_options::none, error)) {
                LocalHistory::record(projectRoot, destination, LocalHistoryAction::CREATED);
                return;
            }
            if (error != std::errc::file_exists) {
                reportError(error);
                return;
            }
        }
    }
}
