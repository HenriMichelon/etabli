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

#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <stdlib.h>
#include <windows.h>
#else
#include <errno.h>
#include <stdio.h>
#include <sys/file.h>
#endif

module etabli.preferences_store;

import std;
import etabli.json;

namespace etabli {
    PreferencesStore::PreferencesStore(
        const std::filesystem::path &application,
        const std::filesystem::path &fileName) {
        const auto directory = getUserDirectory();
        if (!directory.empty()) {
            path = directory / application / fileName;
        }
    }

    std::filesystem::path PreferencesStore::getUserDirectory() {
#ifdef _WIN32
        if (const auto directory = _wgetenv(L"APPDATA"); directory && *directory) {
            return directory;
        }
#else
        if (const auto directory = std::getenv("XDG_CONFIG_HOME"); directory && *directory) {
            const std::filesystem::path configDirectory{directory};
            if (configDirectory.is_absolute()) {
                return configDirectory;
            }
        }
        if (const auto home = std::getenv("HOME"); home && *home) {
            return std::filesystem::path{home} / ".config";
        }
#endif
        return {};
    }

    JsonDocument PreferencesStore::load() const {
        if (path.empty() || !std::filesystem::exists(path)) {
            return {};
        }
        return JsonDocument::load(path);
    }

    void PreferencesStore::update(const std::function<void(const JsonValue &)> &change) const {
        if (path.empty()) {
            throw std::runtime_error{"User preferences directory unavailable"};
        }
        std::filesystem::create_directories(path.parent_path());
        auto lockPath = path;
        lockPath += ".lock";
#ifdef _WIN32
        const auto handle = CreateFileW(
            lockPath.c_str(),
            GENERIC_READ | GENERIC_WRITE,
            FILE_SHARE_READ | FILE_SHARE_WRITE,
            nullptr,
            OPEN_ALWAYS,
            FILE_ATTRIBUTE_NORMAL,
            nullptr);
        const std::unique_ptr<void, decltype(&CloseHandle)> lock{
            handle == INVALID_HANDLE_VALUE ? nullptr : handle,
            CloseHandle};
        OVERLAPPED range{};
        if (!lock || !LockFileEx(handle, LOCKFILE_EXCLUSIVE_LOCK, 0, 1, 0, &range)) {
            throw std::runtime_error{"Could not lock user preferences"};
        }
#else
        const std::unique_ptr<FILE, decltype(&fclose)> lock{fopen(lockPath.c_str(), "a"), fclose};
        if (!lock) {
            throw std::runtime_error{"Could not open user preferences lock"};
        }
        while (flock(fileno(lock.get()), LOCK_EX) != 0) {
            if (errno != EINTR) {
                throw std::runtime_error{"Could not lock user preferences"};
            }
        }
#endif
        const auto document = load();
        change(document.getRoot());
        save(document);
    }

    void PreferencesStore::save(const JsonDocument &document) const {
        if (path.empty()) {
            throw std::runtime_error{"User preferences directory unavailable"};
        }
        std::filesystem::create_directories(path.parent_path());
        auto temporaryPath = path;
        temporaryPath += std::format(".{}.tmp", std::random_device{}());
        try {
            document.save(temporaryPath);
            std::filesystem::rename(temporaryPath, path);
        } catch (...) {
            std::error_code error;
            std::filesystem::remove(temporaryPath, error);
            throw;
        }
    }
}
