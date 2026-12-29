module etabli.app.storage_devices;

import std;

namespace etabli {
    namespace {
        std::string decodeMountPath(std::string_view value) {
            std::string path;
            for (std::size_t index = 0; index < value.size(); ++index) {
                if (value[index] == '\\' && index + 3 < value.size()) {
                    path += static_cast<char>(
                        (value[index + 1] - '0') * 64 + (value[index + 2] - '0') * 8 + value[index + 3] - '0');
                    index += 3;
                } else {
                    path += value[index];
                }
            }
            return path;
        }

        void collectDisks(
            std::filesystem::path device,
            std::set<std::string> &disks) {
            std::error_code error;
            device = std::filesystem::canonical(device, error);
            if (error) {
                return;
            }
            if (std::filesystem::exists(device / "partition", error)) {
                device = device.parent_path();
            }
            if (std::filesystem::exists(device / "device", error) &&
                !device.string().starts_with("/sys/devices/virtual/")) {
                disks.insert(device.filename().string());
            }
            for (std::filesystem::directory_iterator item{device / "slaves", error};
                 !error && item != std::filesystem::directory_iterator{};
                 item.increment(error)) {
                collectDisks(item->path(), disks);
            }
        }
    }

    std::vector<StorageDevice> getStorageDevices() {
        std::map<std::string, std::set<std::filesystem::path>> disks;
        std::error_code error;
        for (std::filesystem::directory_iterator item{"/sys/block", error};
             !error && item != std::filesystem::directory_iterator{};
             item.increment(error)) {
            std::set<std::string> names;
            collectDisks(item->path(), names);
            for (const auto &name : names) {
                disks.try_emplace(name);
            }
        }
        std::ifstream mounts{"/proc/self/mountinfo"};
        for (std::string line; std::getline(mounts, line);) {
            std::istringstream fields{line};
            std::string id, parent, device, root, mount;
            if (!(fields >> id >> parent >> device >> root >> mount)) {
                continue;
            }
            if (device.starts_with("0:")) {
                std::string field;
                while (fields >> field && field != "-") {
                }
                std::string filesystem, source;
                if (fields >> filesystem >> source && source.starts_with("/dev/")) {
                    const auto block = std::filesystem::canonical(decodeMountPath(source), error);
                    if (!error) {
                        device = (std::filesystem::path{"/sys/class/block"} / block.filename()).string();
                    }
                }
            }
            std::set<std::string> names;
            collectDisks(std::filesystem::path{"/sys/dev/block"} / device, names);
            for (const auto &name : names) {
                disks[name].insert(decodeMountPath(mount));
            }
        }
        std::vector<StorageDevice> result;
        for (const auto &[name, volumes] : disks) {
            result.push_back({name, {volumes.begin(), volumes.end()}});
        }
        return result;
    }

    std::filesystem::path getHomeDirectory() {
        if (const auto *home = std::getenv("HOME"); home && *home) {
            return home;
        }
        return {};
    }
}
