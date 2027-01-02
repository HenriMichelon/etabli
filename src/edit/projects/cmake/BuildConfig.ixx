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

export module etabli.edit.projects.cmake.build_config;

import etabli.json;
import etabli.process_options;

import std;
import etabli.edit.projects.cmake.commands;

export namespace etabli::edit {

    struct BuildConfig {
        static std::string detectLlvmTool(const std::string &name);
        static std::string detectDefaultCompiler(const std::string &clangName);
        static std::string detectVisualStudioGenerator();
        static std::string detectDefaultDebugger();

        static inline const std::string GENERATOR_NINJA{"Ninja"};
        static inline const std::string GENERATOR_VISUAL_STUDIO{detectVisualStudioGenerator()};
        static inline const std::string BUILD_TYPE_DEBUG{"Debug"};
        static inline const std::string BUILD_TYPE_RELEASE{"Release"};

        static inline const std::string DEFAULT_NAME{"default"};
        static inline const std::string DEFAULT_BUILD_DIRECTORY{"build"};
        static inline const std::string DEFAULT_CMAKE{Commands::CMAKE_EXECUTABLE};
        static inline const std::string DEFAULT_C_COMPILER{detectDefaultCompiler(Commands::CLANG_EXECUTABLE)};
        static inline const std::string DEFAULT_CXX_COMPILER{detectDefaultCompiler(Commands::CLANGXX_EXECUTABLE)};
        static inline const std::string DEFAULT_DEBUGGER{detectDefaultDebugger()};
        static inline const std::string DEFAULT_DEBUGGER_EXECUTABLE{
            DEFAULT_DEBUGGER == "LLDB" ? detectLlvmTool(Commands::LLDB_EXECUTABLE) : Commands::GDB_EXECUTABLE};

        std::string name{DEFAULT_NAME};
        std::string cmake{DEFAULT_CMAKE};
        std::string generator{GENERATOR_VISUAL_STUDIO.empty() ? GENERATOR_NINJA : GENERATOR_VISUAL_STUDIO};
        std::string cCompiler{DEFAULT_C_COMPILER};
        std::string cxxCompiler{DEFAULT_CXX_COMPILER};
        std::string debugger{DEFAULT_DEBUGGER};
        std::string debuggerExecutable{DEFAULT_DEBUGGER_EXECUTABLE};
        ProcessEnvironment environment;

        std::string configureParams(const std::string &buildType) const;

        static std::filesystem::path buildDirectory(const std::string &buildType);

        static inline const std::vector<std::string> GENERATORS{
#ifdef _WIN32
            "Visual Studio 17 2022",
#endif
            GENERATOR_NINJA};
        static inline const std::vector<std::string> BUILD_TYPES{BUILD_TYPE_DEBUG, BUILD_TYPE_RELEASE};
        static constexpr auto CONFIGS_KEY{"buildConfigs"};

        static std::vector<BuildConfig> &configs();
        static std::vector<std::string> names(const std::vector<BuildConfig> &configs);
        static std::vector<std::string> names();
        static const BuildConfig &get(const std::string &name);
        static void set(const std::vector<BuildConfig> &configs);
        static void load(const etabli::JsonValue &root);
        static void save(const etabli::JsonValue &root);
    };

}
