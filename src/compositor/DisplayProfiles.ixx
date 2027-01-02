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

#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

export module etabli.compositor.display_profiles;

import std;

namespace {
    class DisplayProfiles {
    private:
        std::filesystem::path path;
        std::map<std::string, std::string> profiles;

        std::map<
            std::string,
            std::string>
        read() const {
            std::map<std::string, std::string> result;
            std::ifstream input{path};
            std::string key;
            std::string value;
            while (input >> std::quoted(key) >> std::quoted(value)) {
                result.insert_or_assign(key, value);
            }
            return result;
        }

    public:
        DisplayProfiles(const char *filename) {
            if (const auto config = std::getenv("XDG_CONFIG_HOME");
                config && std::filesystem::path{config}.is_absolute()) {
                path = config;
            } else if (const auto home = std::getenv("HOME"); home && *home) {
                path = std::filesystem::path{home} / ".config";
            }
            if (path.empty()) {
                return;
            }
            path /= filename;
            profiles = read();
        }

        const char *find(const char *key) const {
            const auto entry = profiles.find(key);
            return entry == profiles.end() ? nullptr : entry->second.c_str();
        }

        void visit(
            const char *prefix,
            void (*callback)(
                void *,
                const char *),
            void *data) const {
            const std::string_view filter{prefix};
            for (auto entry = profiles.lower_bound(prefix);
                 entry != profiles.end() && std::string_view{entry->first}.starts_with(filter);
                 ++entry) {
                callback(data, entry->first.c_str() + filter.size());
            }
        }

        bool change(
            const char *key,
            const char *value,
            const char *oldKey = nullptr,
            const char *selectionKey = nullptr,
            const char *selectionValue = nullptr) {
            if (path.empty()) {
                return false;
            }
            std::filesystem::create_directories(path.parent_path());
            auto lockPath = path;
            lockPath += ".lock";
            const int descriptor = open(lockPath.c_str(), O_CREAT | O_CLOEXEC | O_RDWR, 0600);
            if (descriptor < 0) {
                return false;
            }
            const auto closeDescriptor = [](const int *file) { close(*file); };
            const std::unique_ptr<const int, decltype(closeDescriptor)> lock{&descriptor, closeDescriptor};
            if (flock(descriptor, LOCK_EX) != 0) {
                return false;
            }
            auto updated = read();
            if (oldKey) {
                const auto source = updated.find(oldKey);
                if (source == updated.end() || updated.contains(key)) {
                    return false;
                }
                updated.emplace(key, source->second);
                updated.erase(source);
            } else if (value) {
                updated.insert_or_assign(key, value);
            } else {
                updated.erase(key);
            }
            if (selectionKey) {
                updated.insert_or_assign(selectionKey, selectionValue);
            }
            auto temporary = path;
            temporary += std::format(".{}.tmp", std::random_device{}());
            try {
                std::ofstream output;
                output.exceptions(std::ios::badbit | std::ios::failbit);
                output.open(temporary);
                for (const auto &[name, settings] : updated) {
                    output << std::quoted(name) << ' ' << std::quoted(settings) << '\n';
                }
                output.close();
                std::filesystem::rename(temporary, path);
            } catch (...) {
                std::error_code error;
                std::filesystem::remove(temporary, error);
                return false;
            }
            profiles.swap(updated);
            return true;
        }
    };
}

extern "C" void *etabli_display_profiles_create(bool nested) noexcept {
    try {
        return new DisplayProfiles{nested ? "etabli/display-profiles-nested" : "etabli/display-profiles"};
    } catch (...) {
        return nullptr;
    }
}

extern "C" void *etabli_input_profiles_create(bool nested) noexcept {
    try {
        return new DisplayProfiles{nested ? "etabli/input-profiles-nested" : "etabli/input-profiles"};
    } catch (...) {
        return nullptr;
    }
}

extern "C" void etabli_display_profiles_destroy(void *profiles) noexcept {
    delete static_cast<DisplayProfiles *>(profiles);
}

extern "C" const char *etabli_display_profiles_find(
    const void *profiles,
    const char *key) noexcept {
    try {
        return static_cast<const DisplayProfiles *>(profiles)->find(key);
    } catch (...) {
        return nullptr;
    }
}

extern "C" bool etabli_display_profiles_save(
    void *profiles,
    const char *key,
    const char *value) noexcept {
    try {
        return static_cast<DisplayProfiles *>(profiles)->change(key, value);
    } catch (...) {
        return false;
    }
}

extern "C" bool etabli_display_profiles_edit(
    void *profiles,
    const char *key,
    const char *renamed,
    const char *selectionKey,
    const char *selectionValue) noexcept {
    try {
        auto &store = *static_cast<DisplayProfiles *>(profiles);
        const auto value = store.find(key);
        if (!value) {
            return false;
        }
        if (!renamed) {
            return store.change(key, nullptr, nullptr, selectionKey, selectionValue);
        }
        return !store.find(renamed) && store.change(renamed, value, key, selectionKey, selectionValue);
    } catch (...) {
        return false;
    }
}

extern "C" void etabli_display_profiles_visit(
    const void *profiles,
    const char *prefix,
    void (*callback)(
        void *,
        const char *),
    void *data) noexcept {
    try {
        static_cast<const DisplayProfiles *>(profiles)->visit(prefix, callback, data);
    } catch (...) {
    }
}
