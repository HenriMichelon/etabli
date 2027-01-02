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
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <shlobj.h>
#include <windows.h>

module etabli.app.storage_devices;

import std;

namespace etabli {
    namespace {
        void addOneDriveVolumes(std::vector<StorageDevice> &devices) {
            HKEY accountsKey{};
            if (RegOpenKeyExW(
                    HKEY_CURRENT_USER,
                    L"Software\\Microsoft\\OneDrive\\Accounts",
                    0,
                    KEY_READ,
                    &accountsKey) != ERROR_SUCCESS) {
                return;
            }
            const std::unique_ptr<std::remove_pointer_t<HKEY>, decltype(&RegCloseKey)> accounts{
                accountsKey,
                RegCloseKey};
            constexpr DWORD stringTypes = RRF_RT_REG_SZ | RRF_RT_REG_EXPAND_SZ;
            for (DWORD index = 0;; ++index) {
                std::array<wchar_t, 256> account{};
                DWORD accountLength = static_cast<DWORD>(account.size());
                if (RegEnumKeyExW(
                        accounts.get(),
                        index,
                        account.data(),
                        &accountLength,
                        nullptr,
                        nullptr,
                        nullptr,
                        nullptr) != ERROR_SUCCESS) {
                    break;
                }
                DWORD bytes{};
                if (RegGetValueW(
                        accounts.get(),
                        account.data(),
                        L"UserFolder",
                        stringTypes,
                        nullptr,
                        nullptr,
                        &bytes) != ERROR_SUCCESS ||
                    bytes == 0) {
                    continue;
                }
                std::vector<wchar_t> folder((bytes + sizeof(wchar_t) - 1) / sizeof(wchar_t));
                if (RegGetValueW(
                        accounts.get(),
                        account.data(),
                        L"UserFolder",
                        stringTypes,
                        nullptr,
                        folder.data(),
                        &bytes) != ERROR_SUCCESS) {
                    continue;
                }
                auto path = std::filesystem::path{folder.data()}.lexically_normal();
                if (path.has_relative_path() && !path.has_filename()) {
                    path = path.parent_path();
                }
                std::error_code error;
                if (!path.is_absolute() || !std::filesystem::is_directory(path, error)) {
                    continue;
                }
                if (std::ranges::any_of(devices, [&path](const auto &device) {
                        return std::ranges::any_of(device.mountPoints, [&path](const auto &mountPoint) {
                            return CompareStringOrdinal(mountPoint.c_str(), -1, path.c_str(), -1, TRUE) == CSTR_EQUAL;
                        });
                    })) {
                    continue;
                }
                const auto id = path.u8string();
                const auto name = path.filename().u8string();
                devices.push_back(
                    {"onedrive:" + std::string{id.begin(), id.end()},
                     name.empty() ? "OneDrive" : std::string{name.begin(), name.end()},
                     {path},
                     true,
                     {},
                     {path}});
            }
        }
    }

    std::vector<StorageDevice> getStorageDevices() {
        std::vector<StorageDevice> result;
        std::array<wchar_t, MAX_PATH> volume{};
        const auto search = FindFirstVolumeW(volume.data(), static_cast<DWORD>(volume.size()));
        if (search == INVALID_HANDLE_VALUE) {
            addOneDriveVolumes(result);
            return result;
        }
        do {
            const auto volumePath = std::filesystem::path{volume.data()};
            wchar_t label[MAX_PATH]{};
            GetVolumeInformationW(volume.data(), label, MAX_PATH, nullptr, nullptr, nullptr, nullptr, 0);
            DWORD length{};
            GetVolumePathNamesForVolumeNameW(volume.data(), nullptr, 0, &length);
            std::vector<std::filesystem::path> paths;
            if (length > 0) {
                std::vector<wchar_t> mountPaths(length);
                if (GetVolumePathNamesForVolumeNameW(volume.data(), mountPaths.data(), length, &length)) {
                    for (auto *path = mountPaths.data(); *path; path += std::char_traits<wchar_t>::length(path) + 1) {
                        paths.emplace_back(path);
                    }
                }
            }
            const bool visible = std::ranges::any_of(paths, [](const auto &path) {
                const auto type = GetDriveTypeW(path.c_str());
                return type == DRIVE_FIXED || type == DRIVE_REMOVABLE || type == DRIVE_CDROM;
            });
            const auto id = volumePath.u8string();
            const auto name = label[0]        ? std::filesystem::path{label}.u8string()
                              : paths.empty() ? id
                                              : paths.front().u8string();
            auto mountPoints = paths;
            if (paths.empty()) {
                paths.push_back(volumePath);
            }
            result.push_back(
                {std::string{id.begin(), id.end()},
                 std::string{name.begin(), name.end()},
                 std::move(paths),
                 visible,
                 {},
                 std::move(mountPoints)});
        } while (FindNextVolumeW(search, volume.data(), static_cast<DWORD>(volume.size())));
        FindVolumeClose(search);
        addOneDriveVolumes(result);
        std::ranges::sort(result, {}, &StorageDevice::id);
        return result;
    }

    std::filesystem::path getHomeDirectory() {
        PWSTR path{};
        if (FAILED(SHGetKnownFolderPath(FOLDERID_Profile, 0, nullptr, &path))) {
            return {};
        }
        std::filesystem::path result{path};
        CoTaskMemFree(path);
        return result;
    }
}
