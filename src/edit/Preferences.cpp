module etabli.edit.preferences;

import etabli.json;
import etabli.log;

namespace etabli::edit {
    std::filesystem::path Preferences::getLastProject() const {
        try {
            const auto document = store.load();
            const auto path = document.getRoot().getString("lastProject", "");
            return std::filesystem::path{std::u8string{path.begin(), path.end()}};
        } catch (const std::exception &error) {
            Log::warning("Could not load Edit preferences: ", error.what());
            return {};
        }
    }

    void Preferences::setLastProject(const std::filesystem::path &directory) const {
        try {
            const auto path = directory.u8string();
            const auto document = store.load();
            document.getRoot().set("lastProject", std::string{path.begin(), path.end()});
            store.save(document);
        } catch (const std::exception &error) {
            Log::warning("Could not save Edit preferences: ", error.what());
        }
    }

    DockedPanelDimensions Preferences::getDockedPanelDimensions(const DockedPanelDimensions defaults) const {
        try {
            const auto document = store.load();
            const auto root = document.getRoot();
            const auto sidebarWidth = root.getFloat("leftDockWidth", defaults.sidebarWidth);
            const auto bottomHeight = root.getFloat("bottomDockHeight", defaults.bottomHeight);
            return {
                std::isfinite(sidebarWidth) && sidebarWidth > 0.0f ? sidebarWidth : defaults.sidebarWidth,
                std::isfinite(bottomHeight) && bottomHeight > 0.0f ? bottomHeight : defaults.bottomHeight};
        } catch (const std::exception &error) {
            Log::warning("Could not load Edit dock dimensions: ", error.what());
            return defaults;
        }
    }

    void Preferences::setSidebarWidth(const float width) const { setDockDimension("leftDockWidth", width); }

    void Preferences::setBottomPanelHeight(const float height) const { setDockDimension("bottomDockHeight", height); }

    void Preferences::setDockDimension(
        const std::string &key,
        const float value) const {
        try {
            const auto document = store.load();
            document.getRoot().set(key, value);
            store.save(document);
        } catch (const std::exception &error) {
            Log::warning("Could not save Edit dock dimensions: ", error.what());
        }
    }
}
