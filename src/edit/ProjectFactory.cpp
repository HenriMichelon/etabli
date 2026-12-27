module etabli.edit.project_factory;

import std;
import etabli.edit.cmake_project;
import etabli.edit.project;

namespace etabli::edit {
    std::shared_ptr<Project> ProjectFactory::create(const std::filesystem::path &directory) {
        static constexpr auto detectors = std::array{&CMakeProject::detect};
        for (const auto detect : detectors) {
            if (auto project = detect(directory)) {
                return project;
            }
        }
        return std::make_shared<Project>(directory);
    }
}
