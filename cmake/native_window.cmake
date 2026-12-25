if(WIN32)
    set(native_window_backend "${SRC_DIR}/platform/win32/Win32Window.ixx")
    target_link_libraries(etabli PRIVATE user32)
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(XCB REQUIRED IMPORTED_TARGET xcb)
    pkg_check_modules(WAYLAND REQUIRED IMPORTED_TARGET wayland-client wayland-cursor)
    pkg_check_modules(XKBCOMMON REQUIRED IMPORTED_TARGET xkbcommon)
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
    target_sources(etabli PRIVATE "${xdg_shell_code}" "${xdg_shell_header}")
    target_include_directories(etabli PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
    target_link_libraries(etabli PRIVATE PkgConfig::XCB PkgConfig::WAYLAND PkgConfig::XKBCOMMON)
    set(native_window_backend
        "${SRC_DIR}/platform/x11/X11Window.ixx"
        "${SRC_DIR}/platform/wayland/WaylandWindow.ixx"
    )
else()
    message(FATAL_ERROR "NativeWindow requires Linux or Windows")
endif()

target_sources(etabli PRIVATE FILE_SET native_window_backends TYPE CXX_MODULES FILES ${native_window_backend})
