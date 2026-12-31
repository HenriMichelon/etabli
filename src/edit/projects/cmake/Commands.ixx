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
