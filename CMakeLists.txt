# GNU LGPL v3 with AI Restrictions
# Copyright (c) 2026-present, Henri Michelon
#
# This software is licensed under the GNU Lesser General Public
# License version 3 (LGPL v3), with additional restrictions
# prohibiting its use for training or improving artificial
# intelligence and machine learning systems.
#
# Commercial use, modification, and redistribution are permitted,
# subject to the terms and conditions of the license.
#
# This software is provided "AS IS", without warranty of any kind.
#
# See the LICENSE file at the root of this repository for
# the complete license terms and conditions.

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
    if(CMAKE_INSTALL_PREFIX_INITIALIZED_TO_DEFAULT AND NOT "$ENV{LOCALAPPDATA}" STREQUAL "")
        file(TO_CMAKE_PATH "$ENV{LOCALAPPDATA}/Etabli" ETABLI_DEFAULT_INSTALL_PREFIX)
        set(CMAKE_INSTALL_PREFIX "${ETABLI_DEFAULT_INSTALL_PREFIX}" CACHE PATH "Install path prefix" FORCE)
    endif()

    set(DIRECTX_BACKEND ON)
    if(CMAKE_GENERATOR MATCHES "^Visual Studio")
        list(APPEND CMAKE_VS_GLOBALS "EnableStdModules=false")
    endif()
endif ()

#######################################################
set(USE_SDL3 OFF)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    option(USE_WAYLAND "Enable native Wayland presentation" ON)
    option(USE_X11 "Enable native X11 presentation via XCB" OFF)
endif()
set(ETABLI_BUNDLED_LIBRARY_OPTIONS)
if(WIN32)
    set(ETABLI_BUNDLED_LIBRARY_OPTIONS EXCLUDE_FROM_ALL)
endif()
add_subdirectory("${VIREO_RHI_PROJECT_DIR}" external_lib_build ${ETABLI_BUNDLED_LIBRARY_OPTIONS})
set(SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/common")
set(SHADERS_SRC_DIR "${SRC_DIR}/shaders")
set(SHADERS_BUILD_DIR "${CMAKE_CURRENT_BINARY_DIR}/shaders")

include(cmake/shaders.cmake)

#######################################################
file(GLOB_RECURSE ETABLI_SOURCES CONFIGURE_DEPENDS "${SRC_DIR}/*.cpp")
list(FILTER ETABLI_SOURCES EXCLUDE REGEX "/platform/[^/]+/Main[.]cpp$")
list(FILTER ETABLI_SOURCES EXCLUDE REGEX "/platform/[^/]+/(DirectoryWatcher|ProcessRunner|RunningApplications|ToolLauncher)[.]cpp$")
list(FILTER ETABLI_SOURCES EXCLUDE REGEX "/platform/win32/Win32WindowManager[.]cpp$")
list(FILTER ETABLI_SOURCES EXCLUDE REGEX "/ui/")
if(WIN32)
    list(APPEND ETABLI_SOURCES
            "${SRC_DIR}/platform/win32/DirectoryWatcher.cpp"
            "${SRC_DIR}/platform/win32/ProcessRunner.cpp"
            "${SRC_DIR}/platform/win32/RunningApplications.cpp"
            "${SRC_DIR}/platform/win32/ToolLauncher.cpp"
            "${SRC_DIR}/platform/win32/Win32WindowManager.cpp")
else()
    list(APPEND ETABLI_SOURCES
            "${SRC_DIR}/platform/linux/DirectoryWatcher.cpp"
            "${SRC_DIR}/platform/linux/ProcessRunner.cpp"
            "${SRC_DIR}/platform/linux/RunningApplications.cpp"
            "${SRC_DIR}/platform/linux/ToolLauncher.cpp")
endif()
file(GLOB_RECURSE ETABLI_MODULES CONFIGURE_DEPENDS "${SRC_DIR}/*.ixx")
list(FILTER ETABLI_MODULES EXCLUDE REGEX "/platform/")
list(FILTER ETABLI_MODULES EXCLUDE REGEX "/ui/")
if(WIN32)
    list(APPEND ETABLI_MODULES "${SRC_DIR}/platform/win32/ShellIcon.ixx")
endif()
file(GLOB_RECURSE ETABLI_SHADERS CONFIGURE_DEPENDS "${SHADERS_SRC_DIR}/*.slang")
add_shaders(etabli_shaders "${SHADERS_BUILD_DIR}" "${SHADERS_SRC_DIR}" ${ETABLI_SHADERS})

add_library(etabli_core STATIC ${ETABLI_SOURCES})
target_sources(etabli_core PUBLIC FILE_SET CXX_MODULES FILES ${ETABLI_MODULES})
vireo_compile_options(etabli_core PUBLIC)
target_compile_features(etabli_core PUBLIC cxx_std_23)
include(cmake/libraries.cmake)
if(WIN32)
    check_libpng()
    check_libjpeg()
else()
    find_package(PNG REQUIRED)
    find_package(JPEG REQUIRED)
endif()
target_link_libraries(etabli_core
        PUBLIC vireo_rhi std-cxx-modules
        PRIVATE harfbuzz ICU::uc PNG::PNG JPEG::JPEG nlohmann_json::nlohmann_json)
target_include_directories(etabli_core SYSTEM PRIVATE
        "$<TARGET_PROPERTY:nlohmann_json::nlohmann_json,INTERFACE_INCLUDE_DIRECTORIES>")
add_dependencies(etabli_core etabli_shaders)

include(cmake/native_window.cmake)
target_sources(etabli_core PUBLIC FILE_SET display_settings_backend TYPE CXX_MODULES FILES
    "${SRC_DIR}/platform/wayland/WaylandDisplaySettings.ixx"
    "${SRC_DIR}/platform/wayland/WaylandInputSettings.ixx")

if(WIN32)
    target_link_libraries(etabli_core PRIVATE dwmapi shell32 version)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(APPLICATIONS_XCB REQUIRED IMPORTED_TARGET xcb)
    target_link_libraries(etabli_core PRIVATE PkgConfig::APPLICATIONS_XCB)
endif()

set(UI_SRC_DIR "${SRC_DIR}/ui")
file(GLOB_RECURSE ETABLI_UI_SOURCES CONFIGURE_DEPENDS "${UI_SRC_DIR}/*.cpp")
file(GLOB_RECURSE ETABLI_UI_MODULES CONFIGURE_DEPENDS "${UI_SRC_DIR}/*.ixx")
if(WIN32)
    target_link_libraries(etabli_core PRIVATE ole32 uuid advapi32 gdi32)
else()
    list(FILTER ETABLI_UI_SOURCES EXCLUDE REGEX "/platform/win32/")
endif()
target_sources(etabli_core
        PRIVATE ${ETABLI_UI_SOURCES}
        PUBLIC FILE_SET ui_modules TYPE CXX_MODULES
        BASE_DIRS "${UI_SRC_DIR}" FILES ${ETABLI_UI_MODULES})

#######################################################
set(EDIT_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/edit")
set(ETABLI_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/etabli")
function(etabli_copy_resource source destination)
    get_filename_component(directory "${destination}" DIRECTORY)
    add_custom_command(
            OUTPUT "${destination}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${directory}"
            COMMAND "${CMAKE_COMMAND}" -E copy "${source}" "${destination}"
            DEPENDS "${source}"
            VERBATIM)
    list(APPEND ETABLI_RESOURCE_FILES "${destination}")
    set(ETABLI_RESOURCE_FILES "${ETABLI_RESOURCE_FILES}" PARENT_SCOPE)
endfunction()

set(ETABLI_RESOURCE_FILES)
set(ETABLI_RESOURCE_DIR "${CMAKE_CURRENT_BINARY_DIR}/etabli")
set(ETABLI_TOOL_CATALOG "${ETABLI_RESOURCE_DIR}/tool-catalog.json")
set(ETABLI_FOLDER_ICONS "${ETABLI_RESOURCE_DIR}/folder-icons.json")
set(ETABLI_FILE_ICONS "${ETABLI_RESOURCE_DIR}/file-icons.json")
etabli_copy_resource("${ETABLI_SRC_DIR}/applications/tool-catalog.json" "${ETABLI_TOOL_CATALOG}")
etabli_copy_resource("${ETABLI_SRC_DIR}/folder-icons.json" "${ETABLI_FOLDER_ICONS}")
etabli_copy_resource("${ETABLI_SRC_DIR}/file-icons.json" "${ETABLI_FILE_ICONS}")
set(ETABLI_ICON_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/icons")
set(ETABLI_ICON_DIR "${CMAKE_CURRENT_BINARY_DIR}/icons")
file(GLOB_RECURSE ETABLI_ICONS
        RELATIVE "${ETABLI_ICON_SRC_DIR}"
        CONFIGURE_DEPENDS
        "${ETABLI_ICON_SRC_DIR}/*.json"
        "${ETABLI_ICON_SRC_DIR}/*.svg"
        "${ETABLI_ICON_SRC_DIR}/*.png"
        "${ETABLI_ICON_SRC_DIR}/*.ico")
foreach(ETABLI_ICON IN LISTS ETABLI_ICONS)
    etabli_copy_resource("${ETABLI_ICON_SRC_DIR}/${ETABLI_ICON}" "${ETABLI_ICON_DIR}/${ETABLI_ICON}")
endforeach()
set(ETABLI_THEME_SRC_DIR "${CMAKE_CURRENT_SOURCE_DIR}/src/themes")
set(ETABLI_THEME_DIR "${CMAKE_CURRENT_BINARY_DIR}/themes")
file(GLOB ETABLI_THEMES
        RELATIVE "${ETABLI_THEME_SRC_DIR}"
        CONFIGURE_DEPENDS
        "${ETABLI_THEME_SRC_DIR}/*.json")
foreach(ETABLI_THEME IN LISTS ETABLI_THEMES)
    etabli_copy_resource("${ETABLI_THEME_SRC_DIR}/${ETABLI_THEME}" "${ETABLI_THEME_DIR}/${ETABLI_THEME}")
endforeach()
set(ETABLI_LOCALE_DIR "${CMAKE_CURRENT_BINARY_DIR}/locale")
file(GLOB ETABLI_LOCALE_FILES CONFIGURE_DEPENDS
        "${SRC_DIR}/locale/*.json"
        "${EDIT_SRC_DIR}/locale/*.json"
        "${ETABLI_SRC_DIR}/locale/*.json")
foreach(catalog IN LISTS ETABLI_LOCALE_FILES)
    get_filename_component(catalogName "${catalog}" NAME)
    etabli_copy_resource("${catalog}" "${ETABLI_LOCALE_DIR}/${catalogName}")
endforeach()

add_custom_target(etabli_resource_files DEPENDS ${ETABLI_RESOURCE_FILES})

if(WIN32)
    enable_language(RC)
endif()

function(etabli_add_application target source_dir resource_file)
    file(GLOB_RECURSE sources CONFIGURE_DEPENDS "${source_dir}/*.cpp")
    file(GLOB_RECURSE modules CONFIGURE_DEPENDS "${source_dir}/*.ixx")
    if(target STREQUAL "etabli")
        list(FILTER sources EXCLUDE REGEX "/etabli/lock/")
        list(FILTER modules EXCLUDE REGEX "/etabli/lock/")
    endif()
    if(WIN32)
        list(FILTER sources EXCLUDE REGEX "/(files/)?platform/linux/")
        list(FILTER modules EXCLUDE REGEX "/platform/linux/")
    else()
        list(FILTER sources EXCLUDE REGEX "/(files/)?platform/win32/")
        list(FILTER modules EXCLUDE REGEX "/platform/win32/")
    endif()
    if(WIN32)
        set_source_files_properties("${source_dir}/${resource_file}" PROPERTIES
                INCLUDE_DIRECTORIES "${CMAKE_CURRENT_SOURCE_DIR}/src"
                OBJECT_DEPENDS "${ETABLI_ICON_SRC_DIR}/etabli/${target}.ico")
        add_executable(${target} WIN32 ${sources} "${SRC_DIR}/platform/win32/Main.cpp"
                "${source_dir}/${resource_file}")
    else()
        add_executable(${target} ${sources} "${SRC_DIR}/platform/posix/Main.cpp")
    endif()
    target_sources(${target} PRIVATE FILE_SET CXX_MODULES FILES ${modules})
    vireo_compile_options(${target} PRIVATE)
    target_link_libraries(${target} PRIVATE etabli_core)
endfunction()

etabli_add_application(edit "${EDIT_SRC_DIR}" Edit.rc)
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
        FILE_SET edit_version_module TYPE CXX_MODULES
        BASE_DIRS "${CMAKE_CURRENT_BINARY_DIR}" FILES "${EDIT_VERSION_MODULE}")
target_link_libraries(edit PRIVATE CURL::libcurl MbedTLS::mbedcrypto miniz)

etabli_add_application(etabli "${ETABLI_SRC_DIR}" Etabli.rc)
add_etabli_sqlite(etabli)
target_link_libraries(etabli_core PRIVATE etabli_sqlite)
target_link_libraries(etabli PRIVATE etabli_sqlite ICU::uc PNG::PNG)
set(SCREENSHOT_SRC_DIR "${ETABLI_SRC_DIR}/screenshot")
if(WIN32)
    target_link_libraries(etabli PRIVATE user32 gdi32 dwmapi comdlg32)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    pkg_check_modules(ETABLI_FILE_CHOOSER_PORTAL REQUIRED IMPORTED_TARGET gio-2.0)
    target_link_libraries(etabli PRIVATE PkgConfig::ETABLI_FILE_CHOOSER_PORTAL)
    pkg_check_modules(ETABLI_SCREENSHOT_X11 REQUIRED IMPORTED_TARGET x11)
    target_link_libraries(etabli PRIVATE PkgConfig::APPLICATIONS_XCB PkgConfig::ETABLI_SCREENSHOT_X11)
    if(NOT USE_WAYLAND)
        set_source_files_properties("${SCREENSHOT_SRC_DIR}/platform/linux/WaylandCapture.cpp" PROPERTIES HEADER_FILE_ONLY TRUE)
    endif()
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux" AND USE_WAYLAND)
    pkg_check_modules(ETABLI_POLKIT_AGENT REQUIRED IMPORTED_TARGET polkit-agent-1>=0.97)
    target_compile_definitions(etabli PRIVATE ETABLI_POLKIT_AGENT)
    target_link_libraries(etabli PRIVATE PkgConfig::ETABLI_POLKIT_AGENT)

    set(screenshot_protocols
        "${SCREENSHOT_SRC_DIR}/platform/linux/wlr-screencopy-v1.xml"
        "${WAYLAND_PROTOCOLS_DIR}/unstable/xdg-output/xdg-output-unstable-v1.xml")
    foreach(protocol IN LISTS screenshot_protocols)
        get_filename_component(protocol_name "${protocol}" NAME_WE)
        set(protocol_code "${CMAKE_CURRENT_BINARY_DIR}/${protocol_name}-screenshot.c")
        add_custom_command(
            OUTPUT "${protocol_code}"
            COMMAND "${WAYLAND_SCANNER}" private-code "${protocol}" "${protocol_code}"
            DEPENDS "${protocol}"
            VERBATIM)
        target_sources(etabli PRIVATE "${protocol_code}")
    endforeach()
    target_compile_definitions(etabli PRIVATE ETABLI_SCREENSHOT_WAYLAND)
    target_link_libraries(etabli PRIVATE PkgConfig::WAYLAND)

    set(window_actions_xml "${SRC_DIR}/platform/wayland/protocols/etabli-window-actions-v1.xml")
    set(window_actions_code "${CMAKE_CURRENT_BINARY_DIR}/etabli-window-actions-protocol.c")
    set(window_actions_client "${CMAKE_CURRENT_BINARY_DIR}/etabli-window-actions-client-protocol.h")
    set(window_actions_server "${CMAKE_CURRENT_BINARY_DIR}/etabli-window-actions-server-protocol.h")
    add_custom_command(
        OUTPUT "${window_actions_code}" "${window_actions_client}" "${window_actions_server}"
        COMMAND "${WAYLAND_SCANNER}" private-code "${window_actions_xml}" "${window_actions_code}"
        COMMAND "${WAYLAND_SCANNER}" client-header "${window_actions_xml}" "${window_actions_client}"
        COMMAND "${WAYLAND_SCANNER}" server-header "${window_actions_xml}" "${window_actions_server}"
        DEPENDS "${window_actions_xml}"
        VERBATIM)
    add_custom_target(etabli-window-actions-protocol
        DEPENDS "${window_actions_code}" "${window_actions_client}" "${window_actions_server}")
    add_dependencies(etabli_core etabli-window-actions-protocol)
    target_sources(etabli_core PRIVATE "${window_actions_code}" "${window_actions_client}")
    set(display_settings_xml "${SRC_DIR}/platform/wayland/protocols/etabli-display-settings-v1.xml")
    set(display_settings_code "${CMAKE_CURRENT_BINARY_DIR}/etabli-display-settings-protocol.c")
    set(display_settings_client "${CMAKE_CURRENT_BINARY_DIR}/etabli-display-settings-client-protocol.h")
    set(display_settings_server "${CMAKE_CURRENT_BINARY_DIR}/etabli-display-settings-server-protocol.h")
    add_custom_command(
        OUTPUT "${display_settings_code}" "${display_settings_client}" "${display_settings_server}"
        COMMAND "${WAYLAND_SCANNER}" private-code "${display_settings_xml}" "${display_settings_code}"
        COMMAND "${WAYLAND_SCANNER}" client-header "${display_settings_xml}" "${display_settings_client}"
        COMMAND "${WAYLAND_SCANNER}" server-header "${display_settings_xml}" "${display_settings_server}"
        DEPENDS "${display_settings_xml}"
        VERBATIM)
    add_custom_target(etabli-display-settings-protocol
        DEPENDS "${display_settings_code}" "${display_settings_client}" "${display_settings_server}")
    add_dependencies(etabli_core etabli-display-settings-protocol)
    target_sources(etabli_core PRIVATE "${display_settings_code}" "${display_settings_client}")
    set(input_settings_xml "${SRC_DIR}/platform/wayland/protocols/etabli-input-settings-v1.xml")
    set(input_settings_code "${CMAKE_CURRENT_BINARY_DIR}/etabli-input-settings-protocol.c")
    set(input_settings_client "${CMAKE_CURRENT_BINARY_DIR}/etabli-input-settings-client-protocol.h")
    set(input_settings_server "${CMAKE_CURRENT_BINARY_DIR}/etabli-input-settings-server-protocol.h")
    add_custom_command(
        OUTPUT "${input_settings_code}" "${input_settings_client}" "${input_settings_server}"
        COMMAND "${WAYLAND_SCANNER}" private-code "${input_settings_xml}" "${input_settings_code}"
        COMMAND "${WAYLAND_SCANNER}" client-header "${input_settings_xml}" "${input_settings_client}"
        COMMAND "${WAYLAND_SCANNER}" server-header "${input_settings_xml}" "${input_settings_server}"
        DEPENDS "${input_settings_xml}"
        VERBATIM)
    add_custom_target(etabli-input-settings-protocol
        DEPENDS "${input_settings_code}" "${input_settings_client}" "${input_settings_server}")
    add_dependencies(etabli_core etabli-input-settings-protocol)
    target_sources(etabli_core PRIVATE "${input_settings_code}" "${input_settings_client}")
    pkg_check_modules(ETABLI_WLROOTS QUIET IMPORTED_TARGET wlroots-0.18)
    if(ETABLI_WLROOTS_FOUND)
        pkg_check_modules(ETABLI_INPUT REQUIRED IMPORTED_TARGET libinput libudev)
        pkg_check_modules(ETABLI_WAYLAND_SERVER REQUIRED IMPORTED_TARGET wayland-server)
        pkg_check_modules(ETABLI_PIXMAN REQUIRED IMPORTED_TARGET pixman-1)
        pkg_check_modules(ETABLI_DECORATION REQUIRED IMPORTED_TARGET pangocairo librsvg-2.0>=2.48 json-c libdrm)
        find_path(ETABLI_PAM_INCLUDE_DIR security/pam_appl.h)
        find_library(ETABLI_PAM_LIBRARY pam)
        if(ETABLI_PAM_INCLUDE_DIR AND ETABLI_PAM_LIBRARY)
            find_package(Threads REQUIRED)
            set(lock_dir "${ETABLI_SRC_DIR}/lock")
            set(lock_xml "${WAYLAND_PROTOCOLS_DIR}/staging/ext-session-lock/ext-session-lock-v1.xml")
            set(lock_code "${CMAKE_CURRENT_BINARY_DIR}/ext-session-lock-protocol.c")
            set(lock_header "${CMAKE_CURRENT_BINARY_DIR}/ext-session-lock-client-protocol.h")
            add_custom_command(
                OUTPUT "${lock_code}" "${lock_header}"
                COMMAND "${WAYLAND_SCANNER}" private-code "${lock_xml}" "${lock_code}"
                COMMAND "${WAYLAND_SCANNER}" client-header "${lock_xml}" "${lock_header}"
                DEPENDS "${lock_xml}"
                VERBATIM)
            add_dependencies(etabli etabli-window-actions-protocol)
            target_sources(etabli PRIVATE
                "${lock_dir}/Lock.cpp" "${lock_dir}/LockScreenWindow.cpp" "${lock_code}" "${lock_header}")
            target_sources(etabli PRIVATE FILE_SET CXX_MODULES FILES
                "${lock_dir}/Lock.ixx" "${lock_dir}/LockScreenWindow.ixx" "${lock_dir}/Authentication.ixx")
            target_include_directories(etabli PRIVATE "${CMAKE_CURRENT_BINARY_DIR}" "${ETABLI_PAM_INCLUDE_DIR}")
            target_link_libraries(etabli PRIVATE
                PkgConfig::WAYLAND PkgConfig::XKBCOMMON
                Threads::Threads "${ETABLI_PAM_LIBRARY}")
            target_compile_definitions(etabli PRIVATE ETABLI_SESSION_LOCK)
        else()
            message(STATUS "PAM development files unavailable. Disabling Établi session locking (install libpam0g-dev on Debian).")
        endif()
        set(compositor_dir "${CMAKE_CURRENT_SOURCE_DIR}/src/compositor")
        set(compositor_protocol_dir "${CMAKE_CURRENT_BINARY_DIR}/compositor")
        set(compositor_xdg_header "${compositor_protocol_dir}/xdg-shell-protocol.h")
        set(compositor_layer_header "${compositor_protocol_dir}/wlr-layer-shell-unstable-v1-protocol.h")
        set(compositor_constraints_header "${compositor_protocol_dir}/pointer-constraints-unstable-v1-protocol.h")
        set(compositor_constraints_xml
            "${WAYLAND_PROTOCOLS_DIR}/unstable/pointer-constraints/pointer-constraints-unstable-v1.xml")
        set(compositor_tablet_header "${compositor_protocol_dir}/tablet-v2-protocol.h")
        set(compositor_tablet_xml "${WAYLAND_PROTOCOLS_DIR}/stable/tablet/tablet-v2.xml")
        if(NOT EXISTS "${compositor_tablet_xml}")
            set(compositor_tablet_xml "${WAYLAND_PROTOCOLS_DIR}/unstable/tablet/tablet-unstable-v2.xml")
        endif()
        add_custom_command(
            OUTPUT "${compositor_xdg_header}" "${compositor_layer_header}"
                "${compositor_tablet_header}" "${compositor_constraints_header}"
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${compositor_protocol_dir}"
            COMMAND "${WAYLAND_SCANNER}" server-header "${xdg_shell_xml}" "${compositor_xdg_header}"
            COMMAND "${WAYLAND_SCANNER}" server-header "${layer_shell_xml}" "${compositor_layer_header}"
            COMMAND "${WAYLAND_SCANNER}" server-header "${compositor_tablet_xml}" "${compositor_tablet_header}"
            COMMAND "${WAYLAND_SCANNER}" server-header "${compositor_constraints_xml}" "${compositor_constraints_header}"
            DEPENDS "${xdg_shell_xml}" "${layer_shell_xml}" "${compositor_tablet_xml}" "${compositor_constraints_xml}"
            VERBATIM)
        add_executable(etabli-compositor
            "${compositor_dir}/Main.cpp"
            "${compositor_dir}/Wlroots.c"
            "${compositor_xdg_header}"
            "${compositor_layer_header}"
            "${compositor_tablet_header}"
            "${compositor_constraints_header}"
            "${window_actions_code}"
            "${window_actions_server}")
        add_dependencies(etabli-compositor etabli-window-actions-protocol etabli-display-settings-protocol
            etabli-input-settings-protocol)
        if(ETABLI_PAM_INCLUDE_DIR AND ETABLI_PAM_LIBRARY)
            target_compile_definitions(etabli-compositor PRIVATE ETABLI_SESSION_LOCK)
        endif()
        target_sources(etabli-compositor PRIVATE FILE_SET CXX_MODULES FILES
            "${compositor_dir}/Compositor.ixx" "${compositor_dir}/DisplayProfiles.ixx"
            "${compositor_dir}/WindowDecoration.ixx")
        target_compile_features(etabli-compositor PRIVATE cxx_std_23)
        set_target_properties(etabli-compositor PROPERTIES CXX_EXTENSIONS OFF)
        target_compile_options(etabli-compositor PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-stdlib=libc++>")
        target_link_options(etabli-compositor PRIVATE -stdlib=libc++ -static-libstdc++)
        target_compile_definitions(etabli-compositor PRIVATE WLR_USE_UNSTABLE)
        target_include_directories(etabli-compositor PRIVATE "${compositor_protocol_dir}" "${CMAKE_CURRENT_BINARY_DIR}")
        target_link_libraries(etabli-compositor PRIVATE
            PkgConfig::ETABLI_WLROOTS PkgConfig::ETABLI_WAYLAND_SERVER PkgConfig::XKBCOMMON
            PkgConfig::ETABLI_DECORATION PkgConfig::ETABLI_INPUT PkgConfig::ETABLI_PIXMAN etabli_core)
        pkg_get_variable(ETABLI_WLROOTS_XWAYLAND wlroots-0.18 have_xwayland)
        if(ETABLI_WLROOTS_XWAYLAND)
            pkg_check_modules(ETABLI_XWAYLAND_XCB REQUIRED IMPORTED_TARGET xcb-icccm xcb-ewmh)
            target_compile_definitions(etabli-compositor PRIVATE ETABLI_XWAYLAND)
            target_link_libraries(etabli-compositor PRIVATE PkgConfig::ETABLI_XWAYLAND_XCB)
        endif()
        add_custom_target(etabli-nested
            COMMAND "${CMAKE_CURRENT_SOURCE_DIR}/src/etabli/etabli-nested"
                "$<TARGET_FILE:etabli-compositor>" "$<TARGET_FILE:etabli>"
            DEPENDS etabli-compositor etabli
            USES_TERMINAL
            VERBATIM)
    else()
        message(STATUS "wlroots-0.18 unavailable. Skipping the Établi Wayland session and etabli-nested.")
    endif()
endif()

if(CMAKE_CONFIGURATION_TYPES)
    set(ETABLI_BUILD_ROOT "${CMAKE_CURRENT_BINARY_DIR}/$<CONFIG>")
    add_custom_target(etabli_resources
            COMMAND "${CMAKE_COMMAND}" -E copy_directory "${ETABLI_LOCALE_DIR}" "${ETABLI_BUILD_ROOT}/locale"
            COMMAND "${CMAKE_COMMAND}" -E copy_directory "${SHADERS_BUILD_DIR}" "${ETABLI_BUILD_ROOT}/shaders"
            COMMAND "${CMAKE_COMMAND}" -E copy_directory "${ETABLI_THEME_DIR}" "${ETABLI_BUILD_ROOT}/themes"
            COMMAND "${CMAKE_COMMAND}" -E copy_directory "${ETABLI_ICON_DIR}" "${ETABLI_BUILD_ROOT}/icons"
            COMMAND "${CMAKE_COMMAND}" -E copy_directory "${ETABLI_RESOURCE_DIR}" "${ETABLI_BUILD_ROOT}/etabli"
            VERBATIM)
    add_dependencies(etabli_resources etabli_resource_files etabli_shaders)
else()
    set(ETABLI_BUILD_ROOT "${CMAKE_CURRENT_BINARY_DIR}")
    add_custom_target(etabli_resources)
    add_dependencies(etabli_resources etabli_resource_files)
endif()
add_dependencies(edit etabli_resources)
add_dependencies(etabli etabli_resources)
if(TARGET etabli-compositor)
    add_dependencies(etabli etabli-compositor)
    add_dependencies(etabli-compositor etabli_resources)
    set_target_properties(etabli-compositor PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${ETABLI_BUILD_ROOT}/bin")
endif()
set_target_properties(edit etabli PROPERTIES RUNTIME_OUTPUT_DIRECTORY "${ETABLI_BUILD_ROOT}/bin")

install(TARGETS edit etabli RUNTIME DESTINATION bin CONFIGURATIONS Release)
install(FILES "${ETABLI_TOOL_CATALOG}" "${ETABLI_FOLDER_ICONS}" "${ETABLI_FILE_ICONS}" DESTINATION etabli CONFIGURATIONS Release)
install(DIRECTORY "${ETABLI_LOCALE_DIR}" "${SHADERS_BUILD_DIR}" "${ETABLI_THEME_DIR}" "${ETABLI_ICON_DIR}"
        DESTINATION . CONFIGURATIONS Release)

if(WIN32)
    target_link_libraries(etabli PRIVATE shell32 ole32 uuid propsys advapi32 powrprof wtsapi32 shlwapi)
    target_link_libraries(edit PRIVATE shell32 ws2_32)
    install(FILES $<TARGET_RUNTIME_DLLS:edit> $<TARGET_RUNTIME_DLLS:etabli>
            DESTINATION bin CONFIGURATIONS Release)
    install(FILES "${ETABLI_SRC_DIR}/scripts/Set-EtabliShell.ps1"
            DESTINATION scripts CONFIGURATIONS Release)
    install(CODE [=[
        if(CMAKE_INSTALL_CONFIG_NAME MATCHES "^[Rr]elease$" AND "$ENV{DESTDIR}" STREQUAL "")
            set(ENV{ETABLI_INSTALL_BIN} "${CMAKE_INSTALL_PREFIX}/bin")
            execute_process(
                COMMAND powershell.exe -NoProfile -NonInteractive -Command [==[
                    $ErrorActionPreference = 'Stop'
                    $programs = [Environment]::GetFolderPath('Programs')
                    if (!$programs) { throw 'Programs folder unavailable' }
                    $folder = Join-Path $programs 'Etabli'
                    $shell = New-Object -ComObject WScript.Shell
                    New-Item -ItemType Directory -Force -Path $folder | Out-Null
                    $binPath = [IO.Path]::GetFullPath($env:ETABLI_INSTALL_BIN)
                    $shortcut = $shell.CreateShortcut((Join-Path $folder 'Edit.lnk'))
                    $shortcut.TargetPath = Join-Path $binPath 'edit.exe'
                    $shortcut.WorkingDirectory = $binPath
                    $shortcut.Save()
                ]==]
                COMMAND_ERROR_IS_FATAL ANY)
            unset(ENV{ETABLI_INSTALL_BIN})
        endif()
    ]=])
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    include(GNUInstallDirs)
    if(TARGET etabli-compositor)
        set(ETABLI_SESSION_SRC_DIR "${ETABLI_SRC_DIR}/session")
        set(ETABLI_SESSION_INSTALL_DIR "${CMAKE_INSTALL_DATADIR}/etabli/session")
        file(RELATIVE_PATH ETABLI_SESSION_RELATIVE_DIR
                "${CMAKE_INSTALL_PREFIX}/bin" "${CMAKE_INSTALL_FULL_DATADIR}/etabli/session")
        configure_file("${ETABLI_SESSION_SRC_DIR}/etabli-session.in"
                "${CMAKE_CURRENT_BINARY_DIR}/etabli-session" @ONLY)
        install(TARGETS etabli-compositor RUNTIME DESTINATION bin CONFIGURATIONS Release)
        install(PROGRAMS "${CMAKE_CURRENT_BINARY_DIR}/etabli-session"
                DESTINATION bin CONFIGURATIONS Release)
        install(FILES "${ETABLI_SESSION_SRC_DIR}/etabli-wayland.desktop"
                DESTINATION "${CMAKE_INSTALL_DATADIR}/wayland-sessions" CONFIGURATIONS Release)
        install(FILES "${ETABLI_SESSION_SRC_DIR}/etabli.portal"
                DESTINATION "${CMAKE_INSTALL_DATADIR}/xdg-desktop-portal/portals" CONFIGURATIONS Release)
        install(FILES "${ETABLI_SESSION_SRC_DIR}/etabli-portals.conf"
                DESTINATION "${CMAKE_INSTALL_DATADIR}/xdg-desktop-portal" CONFIGURATIONS Release)
        install(FILES "${ETABLI_SESSION_SRC_DIR}/keyboard-environment.sh"
                DESTINATION "${ETABLI_SESSION_INSTALL_DIR}" CONFIGURATIONS Release)
    endif()
    set(ETABLI_ICON_INSTALL_DIR "${CMAKE_INSTALL_DATADIR}/icons/hicolor/256x256/apps")
    target_link_libraries(edit PRIVATE liblzma)
    pkg_check_modules(ETABLI_APPLICATION_MENU REQUIRED IMPORTED_TARGET gio-unix-2.0)
    target_link_libraries(etabli PRIVATE PkgConfig::ETABLI_APPLICATION_MENU)
    install(FILES "${EDIT_SRC_DIR}/edit.desktop"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/applications" CONFIGURATIONS Release RENAME etabli-edit.desktop)
    install(FILES "${ETABLI_ICON_SRC_DIR}/etabli/edit.png"
            DESTINATION "${ETABLI_ICON_INSTALL_DIR}" CONFIGURATIONS Release RENAME etabli-edit.png)
    install(FILES "${ETABLI_SRC_DIR}/etabli.desktop"
            DESTINATION "${CMAKE_INSTALL_DATADIR}/applications" CONFIGURATIONS Release)
    install(FILES "${ETABLI_ICON_SRC_DIR}/etabli/etabli.png"
            DESTINATION "${ETABLI_ICON_INSTALL_DIR}" CONFIGURATIONS Release)
endif()
