export module etabli.preferences_store;

import std;
import etabli.json;

export namespace etabli {
    class PreferencesStore {
    public:
        PreferencesStore(
            const std::filesystem::path &application,
            const std::filesystem::path &fileName);

        const std::filesystem::path &getPath() const { return path; }
        JsonDocument load() const;
        void save(const JsonDocument &document) const;

    private:
        std::filesystem::path path;

        static std::filesystem::path getUserDirectory();
    };
}
