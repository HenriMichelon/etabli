module etabli.app.file_operations;

import std;
import etabli.locale;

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
        bool move) {
        const auto target = directory / source.filename();
        requireAvailable(target);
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
        if (move) {
            const auto error = renameWithoutReplacement(source, target);
            if (!error) {
                return;
            }
            if (error != std::errc::cross_device_link) {
                throw std::filesystem::filesystem_error{_T("etabli_transfer_failed"), source, target, error};
            }
        }

        const auto temporary = createTransferDirectory(directory);
        const auto pending = temporary / source.filename();
        std::error_code ignored;
        try {
            std::filesystem::copy(
                source,
                pending,
                std::filesystem::copy_options::recursive | std::filesystem::copy_options::copy_symlinks);
            publish(pending, target);
        } catch (...) {
            std::filesystem::remove_all(temporary, ignored);
            throw;
        }
        std::filesystem::remove(temporary, ignored);
        if (move) {
            std::filesystem::remove_all(source);
        }
    }
}
