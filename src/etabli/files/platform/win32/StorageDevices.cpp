module;
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <shlobj.h>
#include <windows.h>

module etabli.app.storage_devices;

import std;

namespace etabli {
    std::vector<StorageDevice> getStorageDevices() {
        std::vector<StorageDevice> result;
        std::array<wchar_t, MAX_PATH> volume{};
        const auto search = FindFirstVolumeW(volume.data(), static_cast<DWORD>(volume.size()));
        if (search == INVALID_HANDLE_VALUE) {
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
