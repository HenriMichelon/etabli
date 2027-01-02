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

if(WIN32)
    set(native_window_backend
        "${SRC_DIR}/platform/win32/Win32Window.ixx"
        "${SRC_DIR}/platform/win32/Win32LinkDropTarget.ixx")
    target_link_libraries(etabli_core PRIVATE user32)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    if(USE_X11 OR USE_WAYLAND)
        find_package(PkgConfig REQUIRED)
        pkg_check_modules(XKBCOMMON REQUIRED IMPORTED_TARGET xkbcommon)
        target_link_libraries(etabli_core PRIVATE PkgConfig::XKBCOMMON)
    endif()
    if(USE_X11)
        pkg_check_modules(XCB REQUIRED IMPORTED_TARGET xcb xcb-render)
        target_compile_definitions(etabli_core PRIVATE USE_X11)
        target_link_libraries(etabli_core PRIVATE PkgConfig::XCB)
        list(APPEND native_window_backend "${SRC_DIR}/platform/x11/X11Window.ixx")
    endif()
    if(USE_WAYLAND)
        pkg_check_modules(WAYLAND REQUIRED IMPORTED_TARGET wayland-client wayland-cursor)
        pkg_get_variable(WAYLAND_PROTOCOLS_DIR wayland-protocols pkgdatadir)
        find_program(WAYLAND_SCANNER wayland-scanner REQUIRED)
        set(xdg_shell_xml "${WAYLAND_PROTOCOLS_DIR}/stable/xdg-shell/xdg-shell.xml")
        if(NOT EXISTS "${xdg_shell_xml}")
            message(FATAL_ERROR "The wayland-protocols package with stable xdg-shell is required")
        endif()
        set(xdg_shell_code "${CMAKE_CURRENT_BINARY_DIR}/xdg-shell-protocol.c")
        set(xdg_shell_header "${CMAKE_CURRENT_BINARY_DIR}/xdg-shell-client-protocol.h")
        add_custom_command(
            OUTPUT "${xdg_shell_code}" "${xdg_shell_header}"
            COMMAND "${WAYLAND_SCANNER}" private-code "${xdg_shell_xml}" "${xdg_shell_code}"
            COMMAND "${WAYLAND_SCANNER}" client-header "${xdg_shell_xml}" "${xdg_shell_header}"
            DEPENDS "${xdg_shell_xml}"
            VERBATIM
        )
        set(xdg_decoration_xml "${WAYLAND_PROTOCOLS_DIR}/unstable/xdg-decoration/xdg-decoration-unstable-v1.xml")
        set(xdg_decoration_code "${CMAKE_CURRENT_BINARY_DIR}/xdg-decoration-protocol.c")
        set(xdg_decoration_header "${CMAKE_CURRENT_BINARY_DIR}/xdg-decoration-client-protocol.h")
        add_custom_command(
            OUTPUT "${xdg_decoration_code}" "${xdg_decoration_header}"
            COMMAND "${WAYLAND_SCANNER}" private-code "${xdg_decoration_xml}" "${xdg_decoration_code}"
            COMMAND "${WAYLAND_SCANNER}" client-header "${xdg_decoration_xml}" "${xdg_decoration_header}"
            DEPENDS "${xdg_decoration_xml}"
            VERBATIM
        )
        set(xdg_activation_xml "${WAYLAND_PROTOCOLS_DIR}/staging/xdg-activation/xdg-activation-v1.xml")
        set(xdg_activation_code "${CMAKE_CURRENT_BINARY_DIR}/xdg-activation-protocol.c")
        set(xdg_activation_header "${CMAKE_CURRENT_BINARY_DIR}/xdg-activation-client-protocol.h")
        add_custom_command(
            OUTPUT "${xdg_activation_code}" "${xdg_activation_header}"
            COMMAND "${WAYLAND_SCANNER}" private-code "${xdg_activation_xml}" "${xdg_activation_code}"
            COMMAND "${WAYLAND_SCANNER}" client-header "${xdg_activation_xml}" "${xdg_activation_header}"
            DEPENDS "${xdg_activation_xml}"
            VERBATIM
        )
        set(layer_shell_xml "${SRC_DIR}/platform/wayland/protocols/wlr-layer-shell-unstable-v1.xml")
        set(layer_shell_code "${CMAKE_CURRENT_BINARY_DIR}/wlr-layer-shell-protocol.c")
        set(layer_shell_header "${CMAKE_CURRENT_BINARY_DIR}/wlr-layer-shell-client-protocol.h")
        add_custom_command(
            OUTPUT "${layer_shell_code}" "${layer_shell_header}"
            COMMAND "${WAYLAND_SCANNER}" private-code "${layer_shell_xml}" "${layer_shell_code}"
            COMMAND "${WAYLAND_SCANNER}" client-header "${layer_shell_xml}" "${layer_shell_header}"
            DEPENDS "${layer_shell_xml}"
            VERBATIM
        )
        set(foreign_toplevel_xml "${SRC_DIR}/platform/wayland/protocols/wlr-foreign-toplevel-management-unstable-v1.xml")
        set(foreign_toplevel_code "${CMAKE_CURRENT_BINARY_DIR}/wlr-foreign-toplevel-management-protocol.c")
        set(foreign_toplevel_header "${CMAKE_CURRENT_BINARY_DIR}/wlr-foreign-toplevel-management-client-protocol.h")
        add_custom_command(
            OUTPUT "${foreign_toplevel_code}" "${foreign_toplevel_header}"
            COMMAND "${WAYLAND_SCANNER}" private-code "${foreign_toplevel_xml}" "${foreign_toplevel_code}"
            COMMAND "${WAYLAND_SCANNER}" client-header "${foreign_toplevel_xml}" "${foreign_toplevel_header}"
            DEPENDS "${foreign_toplevel_xml}"
            VERBATIM
        )
        target_sources(etabli_core PRIVATE
            "${xdg_shell_code}" "${xdg_shell_header}"
            "${xdg_decoration_code}" "${xdg_decoration_header}"
            "${xdg_activation_code}" "${xdg_activation_header}"
            "${layer_shell_code}" "${layer_shell_header}"
            "${foreign_toplevel_code}" "${foreign_toplevel_header}")
        target_include_directories(etabli_core PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
        target_compile_definitions(etabli_core PRIVATE USE_WAYLAND)
        target_link_libraries(etabli_core PRIVATE PkgConfig::WAYLAND)
        list(APPEND native_window_backend
            "${SRC_DIR}/platform/wayland/WaylandWindow.ixx"
            "${SRC_DIR}/platform/wayland/WaylandPopup.ixx"
            "${SRC_DIR}/platform/wayland/WaylandToplevels.ixx")
    endif()
else()
    message(FATAL_ERROR "NativeWindow requires Linux or Windows")
endif()

if(native_window_backend)
    target_sources(etabli_core PRIVATE FILE_SET native_window_backends TYPE CXX_MODULES FILES ${native_window_backend})
endif()
