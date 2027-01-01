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
