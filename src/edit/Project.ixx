export module etabli.edit.project;

import std;
import etabli.edit.project_preferences;

export namespace etabli::edit {
    class Project {
    public:
        Project(std::filesystem::path directory)
            : directory{std::move(directory)},
              preferences{this->directory} {}

        const auto &getDirectory() const { return directory; }
        auto &getPreferences() { return preferences; }
        const auto &getPreferences() const { return preferences; }

    private:
        std::filesystem::path directory;
        ProjectPreferences preferences;
    };
}
