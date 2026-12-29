export module etabli.app.storage_devices;

import std;

export namespace etabli {
    struct StorageDevice {
        std::string name;
        std::vector<std::filesystem::path> volumes;
    };

    std::vector<StorageDevice> getStorageDevices();
    std::filesystem::path getHomeDirectory();
}
