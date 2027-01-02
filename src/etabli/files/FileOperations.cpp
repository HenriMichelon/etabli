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

module etabli.app.file_operations;

import std;
import etabli.locale;
import etabli.app.preferences;

namespace etabli {
    namespace {
        std::filesystem::path childPath(
            const std::filesystem::path &directory,
            std::string_view name) {
            const std::filesystem::path child{std::u8string{name.begin(), name.end()}};
            if (child.empty() || child == "." || child == ".." || child.has_root_path() || child.has_parent_path() ||
                name.contains('\0')
#ifdef _WIN32
                || name.find_first_of(":*?\"<>|") != std::string_view::npos || name.ends_with('.') ||
                name.ends_with(' ')
#endif
            ) {
                throw std::runtime_error{_T("etabli_invalid_name")};
            }
            return directory / child;
        }

        void requireAvailable(const std::filesystem::path &path) {
            if (std::filesystem::exists(std::filesystem::symlink_status(path))) {
                throw std::runtime_error{_T("etabli_name_exists")};
            }
        }

        void publish(
            const std::filesystem::path &source,
            const std::filesystem::path &target) {
            if (const auto error = renameWithoutReplacement(source, target)) {
                throw std::filesystem::filesystem_error{_T("etabli_transfer_failed"), source, target, error};
            }
        }

        std::filesystem::path createTransferDirectory(const std::filesystem::path &directory) {
            std::random_device random;
            for (int attempt = 0; attempt < 16; ++attempt) {
                const auto candidate = directory / std::format(".etabli-{:x}-{:x}", random(), random());
                if (std::filesystem::create_directory(candidate)) {
                    return candidate;
                }
            }
            throw std::runtime_error{_T("etabli_transfer_failed")};
        }
    }

    bool launchPreferredApplication(
        const std::string &type,
        const std::string &target) {
        const auto id = EtabliPreferences{}.getDefaultApplication(type);
        return !id.empty() && launchFileApplication(type, id, target);
    }

    std::string fileDisplayName(const std::filesystem::path &path) {
        const auto text = path.u8string();
        return {text.begin(), text.end()};
    }

    void createFolder(
        const std::filesystem::path &directory,
        std::string_view name) {
        if (!std::filesystem::create_directory(childPath(directory, name))) {
            throw std::runtime_error{_T("etabli_name_exists")};
        }
    }

    void renameFile(
        const std::filesystem::path &source,
        std::string_view name) {
        const auto target = childPath(source.parent_path(), name);
        if (source != target) {
            requireAvailable(target);
            publish(source, target);
        }
    }

    void transferFile(
        const std::filesystem::path &source,
        const std::filesystem::path &directory,
        bool move,
        bool replace) {
        const auto target = directory / source.filename();
        const auto targetStatus = std::filesystem::symlink_status(target);
        replace = replace && std::filesystem::exists(targetStatus);
        if (!replace) {
            requireAvailable(target);
        } else {
            const auto sourceParent = std::filesystem::canonical(source.parent_path());
            if (std::filesystem::equivalent(sourceParent, directory)) {
                throw std::runtime_error{_T("etabli_name_exists")};
            }
            if (std::filesystem::is_directory(targetStatus)) {
                for (auto parent = sourceParent; !parent.empty();) {
                    if (std::filesystem::equivalent(parent, target)) {
                        throw std::runtime_error{_T("etabli_recursive_copy")};
                    }
                    auto next = parent.parent_path();
                    if (next == parent) {
                        break;
                    }
                    parent = std::move(next);
                }
            }
        }
        if (std::filesystem::is_directory(std::filesystem::symlink_status(source))) {
            for (auto parent = std::filesystem::canonical(directory);;) {
                if (std::filesystem::equivalent(source, parent)) {
                    throw std::runtime_error{_T("etabli_recursive_copy")};
                }
                auto next = parent.parent_path();
                if (next.empty() || next == parent) {
                    break;
                }
                parent = std::move(next);
            }
        }
        if (move && !replace) {
            const auto error = renameWithoutReplacement(source, target);
            if (!error) {
                return;
            }
            if (error != std::errc::cross_device_link) {
                throw std::filesystem::filesystem_error{_T("etabli_transfer_failed"), source, target, error};
            }
        }

        const auto temporary = createTransferDirectory(directory);
        const auto pending = temporary / "pending";
        const auto backup = temporary / "backup";
        std::error_code ignored;
        bool backedUp = false;
        bool movedSource = false;
        try {
            if (move && replace) {
                const auto error = renameWithoutReplacement(source, pending);
                movedSource = !error;
                if (error && error != std::errc::cross_device_link) {
                    throw std::filesystem::filesystem_error{_T("etabli_transfer_failed"), source, pending, error};
                }
            }
            if (!movedSource) {
                std::filesystem::copy(
                    source,
                    pending,
                    std::filesystem::copy_options::recursive | std::filesystem::copy_options::copy_symlinks);
            }
            if (replace) {
                publish(target, backup);
                backedUp = true;
            }
            publish(pending, target);
        } catch (...) {
            const auto restoreSource = movedSource ? renameWithoutReplacement(pending, source) : std::error_code{};
            const auto restoreTarget = backedUp ? renameWithoutReplacement(backup, target) : std::error_code{};
            if (restoreSource || restoreTarget) {
                throw std::filesystem::filesystem_error{
                    _T("etabli_transfer_failed"),
                    temporary,
                    restoreSource ? restoreSource : restoreTarget};
            }
            std::filesystem::remove_all(temporary, ignored);
            throw;
        }
        std::filesystem::remove_all(temporary, ignored);
        if (move && !movedSource) {
            std::filesystem::remove_all(source);
        }
    }
}
