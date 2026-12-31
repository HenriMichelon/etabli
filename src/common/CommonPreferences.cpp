module etabli.common_preferences;

import std;
import etabli.json;
import etabli.preferences_store;

namespace etabli {
    std::string CommonPreferences::getLanguage() const {
        const auto document = store.load();
        return document.getRoot().getString("language", "auto");
    }

    void CommonPreferences::setLanguage(const std::string &language) const {
        store.update([&](const JsonValue &root) { root.set("language", language); });
    }

    std::string CommonPreferences::getTheme() const {
        const auto document = store.load();
        return document.getRoot().getString("theme", "etabli3d");
    }

    void CommonPreferences::setTheme(const std::string &theme) const {
        store.update([&](const JsonValue &root) { root.set("theme", theme); });
    }

    std::filesystem::path CommonPreferences::getPath() const { return store.getPath(); }
}
