export module etabli.edit.launch_output_directory;

import std;

export namespace etabli::edit {
    class LaunchOutputDirectory {
    public:
        LaunchOutputDirectory() {
            const auto directory = std::filesystem::temp_directory_path();
            std::random_device random;
            for (int attempt = 0; attempt < 64; ++attempt) {
                const auto candidate = directory / std::format("etabli-launch-{:08x}{:08x}", random(), random());
                if (!std::filesystem::create_directory(candidate)) {
                    continue;
                }
#ifndef _WIN32
                std::error_code error;
                std::filesystem::permissions(candidate, std::filesystem::perms::owner_all, error);
                if (error) {
                    std::filesystem::remove(candidate);
                    throw std::filesystem::filesystem_error("Cannot protect launch output directory", candidate, error);
                }
#endif
                path = candidate;
                break;
            }
            if (path.empty()) {
                throw std::runtime_error("Cannot create launch output directory");
            }
        }

        ~LaunchOutputDirectory() {
            std::error_code error;
            std::filesystem::remove_all(path, error);
        }

        LaunchOutputDirectory(const LaunchOutputDirectory &) = delete;
        LaunchOutputDirectory &operator=(const LaunchOutputDirectory &) = delete;

        const std::filesystem::path &getPath() const { return path; }

    private:
        std::filesystem::path path;
    };
}
