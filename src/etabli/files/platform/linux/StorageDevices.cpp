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
#include <gio/gio.h>

module etabli.app.storage_devices;

import std;
import etabli.locale;

namespace etabli {
    namespace {
        void releaseObject(gpointer object) {
            if (object) {
                g_object_unref(object);
            }
        }

        template <class T> auto own(T *object) {
            return std::unique_ptr<T, decltype(&releaseObject)>{object, releaseObject};
        }

        GVolumeMonitor *getMonitor() {
            static const auto monitor = own(g_volume_monitor_get());
            return monitor.get();
        }

        auto getVolumes() {
            return std::unique_ptr<GList, void (*)(GList *)>{
                g_volume_monitor_get_volumes(getMonitor()),
                [](GList *list) { g_list_free_full(list, releaseObject); }};
        }

        std::string takeString(char *value) {
            const std::unique_ptr<char, decltype(&g_free)> owned{value, g_free};
            return value ? value : "";
        }

        std::string decodeMountField(std::string_view value) {
            std::string result;
            for (std::size_t index = 0; index < value.size(); ++index) {
                if (value[index] == '\\' && index + 3 < value.size()) {
                    result += static_cast<char>(
                        (value[index + 1] - '0') * 64 + (value[index + 2] - '0') * 8 + value[index + 3] - '0');
                    index += 3;
                } else {
                    result += value[index];
                }
            }
            return result;
        }

        std::string decodeDeviceName(std::string_view value) {
            std::string name;
            while (!value.empty()) {
                if (value.size() >= 4 && value.starts_with("\\x")) {
                    unsigned int byte{};
                    const auto *end = value.data() + 4;
                    const auto result = std::from_chars(value.data() + 2, end, byte, 16);
                    if (result.ptr == end && result.ec == std::errc{}) {
                        name += static_cast<char>(byte);
                        value.remove_prefix(4);
                        continue;
                    }
                }
                name += value.front();
                value.remove_prefix(1);
            }
            return name;
        }

        std::filesystem::path getMountPath(GVolume *volume) {
            const auto mount = own(g_volume_get_mount(volume));
            if (!mount || g_mount_is_shadowed(mount.get())) {
                return {};
            }
            const auto root = own(g_mount_get_root(mount.get()));
            return takeString(g_file_get_path(root.get()));
        }

        std::string getVolumeId(
            const std::string &device,
            const std::string &uuid) {
            return uuid.empty() ? device : "uuid/" + uuid;
        }
    }

    std::vector<StorageDevice> getStorageDevices() {
        std::map<std::string, StorageDevice> devices;
        std::map<std::string, std::string> uuids;
        std::error_code error;
        for (std::filesystem::directory_iterator item{"/dev/disk/by-uuid", error};
             !error && item != std::filesystem::directory_iterator{};
             item.increment(error)) {
            std::error_code linkError;
            const auto device = std::filesystem::canonical(item->path(), linkError);
            if (!linkError) {
                uuids.emplace(device.string(), item->path().filename().string());
            }
        }

        for (std::filesystem::directory_iterator item{"/sys/class/block", error};
             !error && item != std::filesystem::directory_iterator{};
             item.increment(error)) {
            const auto name = item->path().filename().string();
            std::ifstream number{item->path() / "dev"};
            std::string majorMinor;
            number >> majorMinor;
            if (majorMinor.empty()) {
                continue;
            }

            std::ifstream properties{"/run/udev/data/b" + majorMinor};
            std::string type, label, encodedLabel, uuid, partitionUuid;
            for (std::string line; std::getline(properties, line);) {
                if (line.starts_with("E:ID_FS_TYPE=")) {
                    type = line.substr(13);
                } else if (line.starts_with("E:ID_FS_LABEL=")) {
                    label = line.substr(14);
                } else if (line.starts_with("E:ID_FS_LABEL_ENC=")) {
                    encodedLabel = line.substr(std::string_view{"E:ID_FS_LABEL_ENC="}.size());
                } else if (line.starts_with("E:ID_FS_UUID=")) {
                    uuid = line.substr(13);
                } else if (line.starts_with("E:ID_PART_ENTRY_UUID=")) {
                    partitionUuid = line.substr(std::string_view{"E:ID_PART_ENTRY_UUID="}.size());
                }
            }
            const auto device = "/dev/" + name;
            const auto knownUuid = uuids.find(device);
            if (uuid.empty() && knownUuid != uuids.end()) {
                uuid = knownUuid->second;
            }
            std::error_code partitionError;
            if (type.empty() && uuid.empty() && !std::filesystem::exists(item->path() / "partition", partitionError)) {
                continue;
            }
            const auto stableId = uuid.empty() && !partitionUuid.empty() ? "partuuid/" + partitionUuid
                                                                         : getVolumeId(device, uuid);
            if (!encodedLabel.empty()) {
                label = decodeDeviceName(encodedLabel);
            }
            devices.emplace(device, StorageDevice{stableId, std::move(label), {}, false});
        }

        std::string rootDevice;
        std::ifstream mounts{"/proc/self/mountinfo"};
        for (std::string line; std::getline(mounts, line);) {
            std::istringstream fields{line};
            std::string id, parent, number, root, mount, field;
            if (!(fields >> id >> parent >> number >> root >> mount)) {
                continue;
            }
            while (fields >> field && field != "-") {
            }
            std::string filesystem, source;
            if (!(fields >> filesystem >> source)) {
                continue;
            }
            const auto mountPoint = decodeMountField(mount);
            std::filesystem::path device;
            if (source.starts_with("/dev/")) {
                device = std::filesystem::canonical(decodeMountField(source), error);
            }
            if (device.empty()) {
                if (mountPoint != "/") {
                    continue;
                }
                const auto block = std::filesystem::canonical(std::filesystem::path{"/sys/dev/block"} / number, error);
                device = error ? std::filesystem::path{"root"} : std::filesystem::path{"/dev"} / block.filename();
            }
            if (mountPoint == "/") {
                rootDevice = device.string();
            }
            auto &volume = devices.try_emplace(device.string(), StorageDevice{device.string(), {}, {}, false})
                               .first->second;
            volume.mountPoints.emplace_back(mountPoint);
        }
        if (rootDevice.empty()) {
            rootDevice = "root";
            devices.emplace(rootDevice, StorageDevice{rootDevice, {}, {}, false, {}, {"/"}});
        }

        const auto volumes = getVolumes();
        for (auto *item = volumes.get(); item; item = item->next) {
            auto *volume = G_VOLUME(item->data);
            auto device = takeString(g_volume_get_identifier(volume, G_VOLUME_IDENTIFIER_KIND_UNIX_DEVICE));
            if (!device.starts_with("/dev/")) {
                continue;
            }
            const auto canonical = std::filesystem::canonical(device, error);
            if (!error) {
                device = canonical.string();
            }
            const auto uuid = takeString(g_volume_get_uuid(volume));
            auto &entry = devices.try_emplace(device, StorageDevice{getVolumeId(device, uuid), {}, {}, false})
                              .first->second;
            if (entry.name.empty()) {
                entry.name = takeString(g_volume_get_name(volume));
            }
            const auto mount = getMountPath(volume);
            if (!mount.empty()) {
                entry.volumes.assign(1, mount);
                entry.mountPoints.push_back(mount);
            }
            entry.visibleByDefault = !mount.empty() || (entry.mountPoints.empty() && g_volume_can_mount(volume));
        }

        const std::unique_ptr<GList, void (*)(GList *)> visibleMounts{
            g_volume_monitor_get_mounts(getMonitor()),
            [](GList *list) { g_list_free_full(list, releaseObject); }};
        for (auto *item = visibleMounts.get(); item; item = item->next) {
            auto *mount = G_MOUNT(item->data);
            if (g_mount_is_shadowed(mount) || own(g_mount_get_volume(mount))) {
                continue;
            }
            const auto root = own(g_mount_get_root(mount));
            const auto path = takeString(g_file_get_path(root.get()));
            if (path.empty()) {
                continue;
            }
            for (auto &[device, volume] : devices) {
                if (std::ranges::contains(volume.mountPoints, std::filesystem::path{path})) {
                    volume.visibleByDefault = true;
                    if (volume.name.empty()) {
                        volume.name = takeString(g_mount_get_name(mount));
                    }
                    break;
                }
            }
        }

        std::map<std::string, std::size_t> idCounts;
        for (const auto &[device, volume] : devices) {
            ++idCounts[volume.id];
        }
        std::vector<StorageDevice> result;
        for (auto &[device, volume] : devices) {
            if (device.starts_with("/dev/")) {
                volume.mountDevice = device;
            }
            if (idCounts[volume.id] > 1) {
                volume.id += device;
            }
            std::ranges::sort(volume.mountPoints);
            const auto duplicates = std::ranges::unique(volume.mountPoints);
            volume.mountPoints.erase(duplicates.begin(), duplicates.end());
            if (device == rootDevice) {
                volume.name = _T("etabli_system_filesystem");
                volume.visibleByDefault = true;
                volume.volumes.assign(1, "/");
            } else {
                if (volume.volumes.empty()) {
                    volume.volumes = volume.mountPoints;
                }
                if (volume.name.empty()) {
                    volume.name = volume.volumes.empty() ? device : volume.volumes.front().string();
                }
            }
            result.push_back(std::move(volume));
        }
        std::ranges::sort(result, {}, &StorageDevice::id);
        return result;
    }

    bool processStorageDeviceEvents() {
        static bool changed{};
        static const auto connected = [] {
            const auto notify = +[](GVolumeMonitor *, GObject *, gpointer) { changed = true; };
            for (const auto *signal :
                 {"volume-added",
                  "volume-removed",
                  "volume-changed",
                  "mount-added",
                  "mount-removed",
                  "mount-changed"}) {
                g_signal_connect(getMonitor(), signal, G_CALLBACK(notify), nullptr);
            }
            return true;
        }();
        (void)connected;
        for (int count = 0; count < 32 && g_main_context_iteration(nullptr, FALSE); ++count) {
        }
        return std::exchange(changed, false);
    }

    void openStorageDevice(
        const StorageDevice &device,
        std::function<void(
            std::filesystem::path,
            std::string)> completed) {
        if (device.mountDevice.empty()) {
            completed({}, {});
            return;
        }
        const auto volumes = getVolumes();
        for (auto *item = volumes.get(); item; item = item->next) {
            auto *volume = G_VOLUME(item->data);
            const auto source = takeString(g_volume_get_identifier(volume, G_VOLUME_IDENTIFIER_KIND_UNIX_DEVICE));
            std::error_code error;
            if (source != device.mountDevice && std::filesystem::canonical(source, error) != device.mountDevice) {
                continue;
            }
            if (auto path = getMountPath(volume); !path.empty()) {
                completed(std::move(path), {});
                return;
            }
            if (!g_volume_can_mount(volume)) {
                break;
            }
            using Completion = decltype(completed);
            g_volume_mount(
                volume,
                G_MOUNT_MOUNT_NONE,
                nullptr,
                nullptr,
                +[](GObject *object, GAsyncResult *result, gpointer data) {
                    const std::unique_ptr<Completion> callback{static_cast<Completion *>(data)};
                    auto *mounted = G_VOLUME(object);
                    GError *error{};
                    g_volume_mount_finish(mounted, result, &error);
                    const std::unique_ptr<GError, decltype(&g_error_free)> failure{error, g_error_free};
                    (*callback)(getMountPath(mounted), error ? error->message : "");
                },
                new Completion{std::move(completed)});
            return;
        }
        completed({}, {});
    }

    std::filesystem::path getHomeDirectory() {
        if (const auto *home = std::getenv("HOME"); home && *home) {
            return home;
        }
        return {};
    }
}
