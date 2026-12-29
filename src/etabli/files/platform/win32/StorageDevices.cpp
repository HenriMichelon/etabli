module;
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <shlobj.h>
#include <windows.h>
#include <winioctl.h>

module etabli.app.storage_devices;

import std;

namespace etabli {
    std::vector<StorageDevice> getStorageDevices() {
        std::map<DWORD, std::set<std::filesystem::path>> disks;
        std::vector<wchar_t> deviceNames(4096);
        while (!QueryDosDeviceW(nullptr, deviceNames.data(), static_cast<DWORD>(deviceNames.size())) &&
               GetLastError() == ERROR_INSUFFICIENT_BUFFER) {
            deviceNames.resize(deviceNames.size() * 2);
        }
        constexpr std::wstring_view diskPrefix{L"PhysicalDrive"};
        for (auto *name = deviceNames.data(); *name; name += std::char_traits<wchar_t>::length(name) + 1) {
            const std::wstring_view device{name};
            if (!device.starts_with(diskPrefix)) {
                continue;
            }
            const auto digits = device.substr(diskPrefix.size());
            if (!digits.empty() && std::ranges::all_of(digits, [](wchar_t ch) { return ch >= L'0' && ch <= L'9'; })) {
                DWORD number{};
                for (const auto digit : digits) {
                    number = number * 10 + static_cast<DWORD>(digit - L'0');
                }
                disks.try_emplace(number);
            }
        }
        std::array<wchar_t, MAX_PATH> volume{};
        const auto search = FindFirstVolumeW(volume.data(), static_cast<DWORD>(volume.size()));
        if (search != INVALID_HANDLE_VALUE) {
            do {
                std::wstring name{volume.data()};
                name.pop_back();
                const auto handle = CreateFileW(
                    name.c_str(),
                    0,
                    FILE_SHARE_READ | FILE_SHARE_WRITE,
                    nullptr,
                    OPEN_EXISTING,
                    0,
                    nullptr);
                if (handle == INVALID_HANDLE_VALUE) {
                    continue;
                }
                STORAGE_DEVICE_NUMBER number{};
                DWORD returned{};
                const auto identified = DeviceIoControl(
                    handle,
                    IOCTL_STORAGE_GET_DEVICE_NUMBER,
                    nullptr,
                    0,
                    &number,
                    sizeof(number),
                    &returned,
                    nullptr);
                CloseHandle(handle);
                if (!identified || number.DeviceType != FILE_DEVICE_DISK || number.DeviceNumber == MAXDWORD) {
                    continue;
                }
                auto &paths = disks[number.DeviceNumber];
                DWORD length{};
                GetVolumePathNamesForVolumeNameW(volume.data(), nullptr, 0, &length);
                if (length == 0) {
                    continue;
                }
                std::vector<wchar_t> mountPaths(length);
                if (GetVolumePathNamesForVolumeNameW(volume.data(), mountPaths.data(), length, &length)) {
                    for (auto *path = mountPaths.data(); *path; path += std::char_traits<wchar_t>::length(path) + 1) {
                        paths.emplace(path);
                    }
                }
            } while (FindNextVolumeW(search, volume.data(), static_cast<DWORD>(volume.size())));
            FindVolumeClose(search);
        }

        std::vector<StorageDevice> result;
        for (const auto &[number, paths] : disks) {
            result.push_back({std::to_string(number), {paths.begin(), paths.end()}});
        }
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
