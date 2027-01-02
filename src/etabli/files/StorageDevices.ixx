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

export module etabli.app.storage_devices;

import std;

export namespace etabli {
    struct StorageDevice {
        std::string id;
        std::string name;
        std::vector<std::filesystem::path> volumes;
        bool visibleByDefault{};
        std::string mountDevice;
        std::vector<std::filesystem::path> mountPoints;

        bool operator==(const StorageDevice &) const = default;
    };

    std::vector<StorageDevice> getStorageDevices();
    std::filesystem::path getHomeDirectory();
#ifdef __linux__
    bool processStorageDeviceEvents();
    void openStorageDevice(
        const StorageDevice &device,
        std::function<void(
            std::filesystem::path,
            std::string)> completed);
#endif
}
