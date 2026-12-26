module etabli.preferences_store;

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
#ifndef __APPLE__
        if (const auto directory = std::getenv("XDG_CONFIG_HOME"); directory && *directory) {
            const std::filesystem::path configDirectory{directory};
            if (configDirectory.is_absolute()) {
                return configDirectory;
            }
        }
#endif
        if (const auto home = std::getenv("HOME"); home && *home) {
#ifdef __APPLE__
            return std::filesystem::path{home} / "Library" / "Application Support";
#else
            return std::filesystem::path{home} / ".config";
#endif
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
