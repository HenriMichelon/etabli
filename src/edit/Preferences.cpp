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
            const JsonDocument document;
            document.getRoot().set("lastProject", std::string{path.begin(), path.end()});
            store.save(document);
        } catch (const std::exception &error) {
            Log::warning("Could not save Edit preferences: ", error.what());
        }
    }
}
