cmake_minimum_required(VERSION 3.29)

#######################################################
project(etabli)
if(NOT WIN32 AND NOT CMAKE_SYSTEM_NAME STREQUAL "Linux")
    message(FATAL_ERROR "Établi supports Linux and Windows only.")
endif()

#######################################################
set(VIREO_RHI_PROJECT_DIR "${CMAKE_CURRENT_SOURCE_DIR}/external/vireo_rhi")
foreach(dir VIREO_RHI)
    if (NOT EXISTS "${${dir}_PROJECT_DIR}/CMakeLists.txt")
        find_package(Git REQUIRED)
        string(TOLOWER "${dir}" module)
        set(module_path "external/${module}")
        execute_process(
                COMMAND "${GIT_EXECUTABLE}" ls-files --stage -- "${module_path}"
                WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
                OUTPUT_VARIABLE module_index_entry
                COMMAND_ERROR_IS_FATAL ANY
        )
        if (NOT module_index_entry MATCHES "^160000 ")
            execute_process(
                    COMMAND "${GIT_EXECUTABLE}" submodule add -f -b main
                    "https://codeberg.org/LysaEngine/${module}.git" "${module_path}"
                    WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
                    COMMAND_ERROR_IS_FATAL ANY
            )
        endif()
        execute_process(
                COMMAND "${GIT_EXECUTABLE}" submodule update --init --recursive -- "${module_path}"
                WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
                COMMAND_ERROR_IS_FATAL ANY
        )
        if (NOT EXISTS "${${dir}_PROJECT_DIR}/CMakeLists.txt")
            message(FATAL_ERROR "${module_path}/CMakeLists.txt is missing after initializing the submodule")
        endif()
    endif()
endforeach()

#######################################################
if(WIN32)
    set(DIRECTX_BACKEND ON)
    if(CMAKE_GENERATOR MATCHES "^Visual Studio")
        list(APPEND CMAKE_VS_GLOBALS "EnableStdModules=false")
    endif()
endif ()

#######################################################
set(USE_SDL3 OFF)
add_subdirectory(${VIREO_RHI_PROJECT_DIR} external_lib_build)
set(SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/common")
set(SHADERS_SRC_DIR "${SRC_DIR}/shaders")
set(SHADERS_BUILD_DIR "${CMAKE_CURRENT_BINARY_DIR}/shaders")

include(cmake/shaders.cmake)

#######################################################
file(GLOB_RECURSE ETABLI_SOURCES CONFIGURE_DEPENDS "${SRC_DIR}/*.cpp")
list(FILTER ETABLI_SOURCES EXCLUDE REGEX "/platform/[^/]+/Main[.]cpp$")
list(FILTER ETABLI_SOURCES EXCLUDE REGEX "/platform/[^/]+/(DirectoryWatcher|ProcessRunner)[.]cpp$")
list(FILTER ETABLI_SOURCES EXCLUDE REGEX "/ui/")
if(WIN32)
    list(APPEND ETABLI_SOURCES
            "${SRC_DIR}/platform/win32/DirectoryWatcher.cpp"
            "${SRC_DIR}/platform/win32/ProcessRunner.cpp")
else()
    list(APPEND ETABLI_SOURCES
            "${SRC_DIR}/platform/linux/DirectoryWatcher.cpp"
            "${SRC_DIR}/platform/linux/ProcessRunner.cpp")
endif()
file(GLOB_RECURSE ETABLI_MODULES CONFIGURE_DEPENDS "${SRC_DIR}/*.ixx")
list(FILTER ETABLI_MODULES EXCLUDE REGEX "/platform/")
list(FILTER ETABLI_MODULES EXCLUDE REGEX "/ui/")
file(GLOB_RECURSE ETABLI_SHADERS CONFIGURE_DEPENDS "${SHADERS_SRC_DIR}/*.slang")
add_shaders(etabli_shaders "${SHADERS_BUILD_DIR}" "${SHADERS_SRC_DIR}" ${ETABLI_SHADERS})

add_library(etabli STATIC ${ETABLI_SOURCES})
target_sources(etabli PUBLIC FILE_SET CXX_MODULES FILES ${ETABLI_MODULES})
vireo_compile_options(etabli PUBLIC)
target_compile_features(etabli PUBLIC cxx_std_23)
include(cmake/libraries.cmake)
if(WIN32)
    check_libpng()
    check_libjpeg()
else()
    find_package(PNG REQUIRED)
    find_package(JPEG REQUIRED)
endif()
target_link_libraries(etabli
        PUBLIC vireo_rhi std-cxx-modules
        PRIVATE harfbuzz ICU::uc PNG::PNG JPEG::JPEG nlohmann_json::nlohmann_json)
target_include_directories(etabli SYSTEM PRIVATE
        "$<TARGET_PROPERTY:nlohmann_json::nlohmann_json,INTERFACE_INCLUDE_DIRECTORIES>")
add_dependencies(etabli etabli_shaders)

include(cmake/native_window.cmake)

set(UI_SRC_DIR "${SRC_DIR}/ui")
file(GLOB_RECURSE ETABLI_UI_SOURCES CONFIGURE_DEPENDS "${UI_SRC_DIR}/*.cpp")
file(GLOB_RECURSE ETABLI_UI_MODULES CONFIGURE_DEPENDS "${UI_SRC_DIR}/*.ixx")
if(WIN32)
    target_link_libraries(etabli PRIVATE ole32 uuid advapi32 gdi32)
else()
    list(FILTER ETABLI_UI_SOURCES EXCLUDE REGEX "/platform/win32/")
endif()
target_sources(etabli
        PRIVATE ${ETABLI_UI_SOURCES}
        PUBLIC FILE_SET ui_modules TYPE CXX_MODULES
        BASE_DIRS "${UI_SRC_DIR}" FILES ${ETABLI_UI_MODULES})

#######################################################
set(EDIT_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/edit")
set(EDIT_ICON_DIR "${CMAKE_CURRENT_BINARY_DIR}/icons")
file(GLOB EDIT_ICONS
        RELATIVE "${EDIT_SRC_DIR}/icons"
        CONFIGURE_DEPENDS
        "${EDIT_SRC_DIR}/icons/*.svg"
        "${EDIT_SRC_DIR}/icons/edit.png")
foreach(EDIT_ICON IN LISTS EDIT_ICONS)
    configure_file("${EDIT_SRC_DIR}/icons/${EDIT_ICON}" "${EDIT_ICON_DIR}/${EDIT_ICON}" COPYONLY)
endforeach()
set(EDIT_THEME_PATH "${CMAKE_CURRENT_BINARY_DIR}/themes/default.json")
configure_file("${EDIT_SRC_DIR}/themes/default.json" "${EDIT_THEME_PATH}" COPYONLY)
configure_file("${EDIT_SRC_DIR}/themes/windows95.json" "${CMAKE_CURRENT_BINARY_DIR}/themes/windows95.json" COPYONLY)
configure_file("${EDIT_SRC_DIR}/themes/slate3d.json" "${CMAKE_CURRENT_BINARY_DIR}/themes/slate3d.json" COPYONLY)
configure_file("${EDIT_SRC_DIR}/themes/slate-material.json" "${CMAKE_CURRENT_BINARY_DIR}/themes/slate-material.json" COPYONLY)
configure_file("${EDIT_SRC_DIR}/themes/default-3d.json" "${CMAKE_CURRENT_BINARY_DIR}/themes/default-3d.json" COPYONLY)
set(ETABLI_LOCALE_DIR "${CMAKE_CURRENT_BINARY_DIR}/locale")
file(GLOB ETABLI_LOCALE_FILES CONFIGURE_DEPENDS
        "${SRC_DIR}/locale/*.json"
        "${EDIT_SRC_DIR}/locale/*.json")
foreach(catalog IN LISTS ETABLI_LOCALE_FILES)
    get_filename_component(catalogName "${catalog}" NAME)
    configure_file("${catalog}" "${ETABLI_LOCALE_DIR}/${catalogName}" COPYONLY)
endforeach()

file(GLOB_RECURSE EDIT_SOURCES CONFIGURE_DEPENDS "${EDIT_SRC_DIR}/*.cpp")
file(GLOB_RECURSE EDIT_MODULES CONFIGURE_DEPENDS "${EDIT_SRC_DIR}/*.ixx")

if(WIN32)
    enable_language(RC)
    set_source_files_properties("${EDIT_SRC_DIR}/Edit.rc" PROPERTIES
            INCLUDE_DIRECTORIES "${EDIT_SRC_DIR}"
            OBJECT_DEPENDS "${EDIT_SRC_DIR}/icons/edit.ico")
    add_executable(edit WIN32 ${EDIT_SOURCES}
            "${SRC_DIR}/platform/win32/Main.cpp"
            "${EDIT_SRC_DIR}/Edit.rc")
else()
    add_executable(edit ${EDIT_SOURCES} "${SRC_DIR}/platform/posix/Main.cpp")
endif()
find_package(Git QUIET)
set(editGitVersion "")
if(GIT_FOUND AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/.git")
    execute_process(
            COMMAND "${GIT_EXECUTABLE}" describe --tags --dirty
            WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
            OUTPUT_VARIABLE editGitVersion
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET)
    if(editGitVersion STREQUAL "")
        execute_process(
                COMMAND "${GIT_EXECUTABLE}" symbolic-ref --quiet --short HEAD
                WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
                OUTPUT_VARIABLE editGitVersion
                OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET)
    endif()
    if(editGitVersion STREQUAL "")
        execute_process(
                COMMAND "${GIT_EXECUTABLE}" rev-parse --short HEAD
                WORKING_DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}"
                OUTPUT_VARIABLE editGitVersion
                OUTPUT_STRIP_TRAILING_WHITESPACE
                ERROR_QUIET)
    endif()
endif()
if(editGitVersion STREQUAL "")
    set(editGitVersion "Unknown version")
endif()
string(REPLACE "\\" "\\\\" editGitVersion "${editGitVersion}")
string(REPLACE "\"" "\\\"" editGitVersion "${editGitVersion}")
set(EDIT_VERSION_MODULE "${CMAKE_CURRENT_BINARY_DIR}/EditVersion.ixx")
file(CONFIGURE OUTPUT "${EDIT_VERSION_MODULE}" CONTENT [=[
export module etabli.edit.version;

export namespace etabli::edit {
    inline constexpr char GIT_VERSION[] = "@editGitVersion@";
}
]=] @ONLY)

target_sources(edit PRIVATE
        FILE_SET CXX_MODULES FILES ${EDIT_MODULES}
        FILE_SET edit_version_module TYPE CXX_MODULES
        BASE_DIRS "${CMAKE_CURRENT_BINARY_DIR}" FILES "${EDIT_VERSION_MODULE}")
vireo_compile_options(edit PRIVATE)
target_link_libraries(edit PRIVATE etabli CURL::libcurl MbedTLS::mbedcrypto miniz)

if(CMAKE_CONFIGURATION_TYPES)
    set(EDIT_BUILD_ROOT "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>")
    add_custom_target(edit_resources
            COMMAND "${CMAKE_COMMAND}" -E copy_directory "${ETABLI_LOCALE_DIR}" "${EDIT_BUILD_ROOT}/locale"
            COMMAND "${CMAKE_COMMAND}" -E copy_directory "${SHADERS_BUILD_DIR}" "${EDIT_BUILD_ROOT}/shaders"
            COMMAND "${CMAKE_COMMAND}" -E copy_directory "${CMAKE_CURRENT_BINARY_DIR}/themes" "${EDIT_BUILD_ROOT}/themes"
            COMMAND "${CMAKE_COMMAND}" -E copy_directory "${EDIT_ICON_DIR}" "${EDIT_BUILD_ROOT}/icons"
            VERBATIM)
    add_dependencies(edit_resources etabli_shaders)
    add_dependencies(edit edit_resources)
else()
    set(EDIT_BUILD_ROOT "${CMAKE_CURRENT_BINARY_DIR}")
endif()
set_target_properties(edit PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${EDIT_BUILD_ROOT}/bin")

install(TARGETS edit RUNTIME DESTINATION bin CONFIGURATIONS Release)
install(DIRECTORY "${ETABLI_LOCALE_DIR}" "${SHADERS_BUILD_DIR}" "${CMAKE_CURRENT_BINARY_DIR}/themes" "${EDIT_ICON_DIR}"
        DESTINATION . CONFIGURATIONS Release)

if(WIN32)
    target_link_libraries(edit PRIVATE shell32 ws2_32)
    install(FILES $<TARGET_RUNTIME_DLLS:edit> DESTINATION bin CONFIGURATIONS Release)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    include(GNUInstallDirs)
    set(EDIT_ICON_INSTALL_DIR "${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps")
    target_link_libraries(edit PRIVATE liblzma)
    install(FILES "${EDIT_SRC_DIR}/edit.desktop"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/applications" CONFIGURATIONS Release RENAME etabli-edit.desktop)
    install(FILES "${EDIT_SRC_DIR}/icons/edit.png"
            DESTINATION "${EDIT_ICON_INSTALL_DIR}" CONFIGURATIONS Release RENAME etabli-edit.png)
endif()
