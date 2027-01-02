/*
 * GNU LGPL v3 with AI Restrictions
 * Copyright (c) 2026-present, Henri Michelon
 *
 * This software is licensed under the GNU Lesser General Public
 * License version 3 (LGPL v3), with additional restrictions
 * prohibiting its use for training or improving artificial
 * intelligence and machine learning systems.
 *
 * Commercial use, modification, and redistribution are permitted,
 * subject to the terms and conditions of the license.
 *
 * This software is provided "AS IS", without warranty of any kind.
 *
 * See the LICENSE file at the root of this repository for
 * the complete license terms and conditions.
 */

export module etabli.edit.projects.cmake.helper;

import etabli.process_runner;

import std;
import etabli.edit.projects.cmake.build_config;

export namespace etabli::edit {

    class CMakeHelper {
    public:
        static inline const std::string CMAKE_BUILD_PARAMS{""};

        CMakeHelper(
            const std::filesystem::path &projectDirectory,
            const std::filesystem::path &buildDirectory)
            : directory(projectDirectory),
              buildDir(buildDirectory) {}

        void setConfigureLineCallback(const etabli::ProcessRunner::LineCallback &configureLineCallback) {
            this->onLine = configureLineCallback;
        }

        void setBuildLineCallback(const etabli::ProcessRunner::LineCallback &buildLineCallback) {
            this->onBuildLine = buildLineCallback;
        }

        void writeFileApiQuery() const;

        void writeCompilationDatabase() const;

        void configureFileApi(std::function<void(bool success)> onDone);

        void build(
            const std::string &target,
            std::function<void(bool success)> onDone);

        bool isConfiguring() const { return configureProcess && configureProcess->isRunning(); }

        bool isBuilding() const { return buildProcess && buildProcess->isRunning(); }

        void stopConfigure() { configureProcess.reset(); }

        void stopBuild() { buildProcess.reset(); }

        void terminateConfigure() const { configureProcess->terminate(); }

        void terminateBuild() const { buildProcess->terminate(); }

        struct Dependency {
            std::string name;
            std::filesystem::path directory;
            bool operator==(const Dependency &) const = default;
        };

        std::vector<Dependency> getDependencies() const;

        std::list<std::string> getTargets() const;

        std::optional<std::filesystem::path> getTargetExecutable(const std::string &target) const;

        void setProjectDirectory(const std::filesystem::path &projectDirectory) { directory = projectDirectory; }

        void setBuildDirectory(const std::filesystem::path &buildDirectory) { buildDir = buildDirectory; }

        void setBuildConfig(const BuildConfig &buildConfig) { config = buildConfig; }

        void setBuildType(const std::string &buildType) { this->buildType = buildType; }

        const auto &getBuildType() const { return buildType; }

        const auto &getBuildConfig() const { return config; }

        const std::filesystem::path &getBuildDirectory() const { return buildDir; }

    private:
        std::filesystem::path directory;
        std::filesystem::path buildDir;
        BuildConfig config;
        std::string buildType{BuildConfig::BUILD_TYPE_DEBUG};
        etabli::ProcessRunner::LineCallback onLine;
        etabli::ProcessRunner::LineCallback onBuildLine;
        std::unique_ptr<etabli::ProcessRunner> configureProcess;
        std::unique_ptr<etabli::ProcessRunner> buildProcess;

        void reportFileApiError(const std::exception &error) const;
    };

}
