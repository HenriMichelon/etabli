export module etabli.edit.cmake_project;

import std;
import etabli.edit.project;

export namespace etabli::edit {
    class CMakeProject : public Project {
    public:
        static std::shared_ptr<Project> detect(const std::filesystem::path &directory) {
            auto cmakeListsPath = directory / "CMakeLists.txt";
            std::error_code error;
            if (!std::filesystem::is_regular_file(cmakeListsPath, error)) {
                return {};
            }
            return std::shared_ptr<CMakeProject>{new CMakeProject{directory, std::move(cmakeListsPath)}};
        }

        const std::filesystem::path &getCMakeListsPath() const { return cmakeListsPath; }

    private:
        std::filesystem::path cmakeListsPath;

        CMakeProject(
            const std::filesystem::path &directory,
            std::filesystem::path cmakeListsPath)
            : Project{directory},
              cmakeListsPath{std::move(cmakeListsPath)} {}
    };
}
