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

export module etabli.edit.projects.cmake.commands;

export namespace etabli::edit {
    struct Commands {
        static constexpr char CMAKE_BUILD[] = R"("{}" --build "{}"{} -j {} --config "{}" {})";
        static constexpr char CMAKE_BUILD_TARGET[] = R"( --target "{}")";
        static constexpr char CMAKE_ALL_TARGET[] = "All";
        static constexpr char CMAKE_CONFIGURE[] = R"("{}" -B "{}" {})";
        static constexpr char CMAKE_EXECUTABLE[] = "cmake";
        static constexpr char
            CMAKE_CONFIGURE_VISUAL_STUDIO_PARAMS[] = R"(-G "{}" -DCMAKE_CXX_STANDARD=23 -DCMAKE_BUILD_TYPE="{}")";
        static constexpr char CMAKE_CONFIGURE_PARAMS[] =
            R"(-G "{}" -DCMAKE_EXPORT_COMPILE_COMMANDS=ON -DCMAKE_C_COMPILER="{}" -DCMAKE_CXX_COMPILER="{}" -DCMAKE_CXX_STANDARD=23 -DCMAKE_BUILD_TYPE="{}")";
        static constexpr char MSVC_EXECUTABLE[] = "cl.exe";
        static constexpr char CLANG_EXECUTABLE[] = "clang";
        static constexpr char CLANGXX_EXECUTABLE[] = "clang++";
        static constexpr char GDB_EXECUTABLE[] = "gdb";
        static constexpr char LLDB_EXECUTABLE[] = "lldb";
    };
}
