module;
#include <xcb/xcb.h>
#ifdef ETABLI_XFW
#include <gdk/gdkwayland.h>
#include <gtk/gtk.h>
#include <libxfce4windowing/libxfce4windowing.h>
#include <wayland-client.h>
#endif

module etabli.running_applications;

import std;

namespace etabli {
    namespace {
        using Applications = std::map<std::string, std::string>;
        using Property = std::unique_ptr<xcb_get_property_reply_t, decltype(&std::free)>;

        xcb_atom_t atom(
            xcb_connection_t *connection,
            const std::string_view name) {
            const auto cookie = xcb_intern_atom(connection, false, name.size(), name.data());
            const std::unique_ptr<xcb_intern_atom_reply_t, decltype(&std::free)> reply{
                xcb_intern_atom_reply(connection, cookie, nullptr),
                std::free};
            return reply ? reply->atom : static_cast<xcb_atom_t>(XCB_ATOM_NONE);
        }

        Property property(
            xcb_connection_t *connection,
            xcb_get_property_cookie_t cookie) {
            return Property{xcb_get_property_reply(connection, cookie, nullptr), std::free};
        }

        template <typename Value>
        std::span<const Value> values(
            const Property &reply,
            xcb_atom_t type) {
            if (!reply || reply->type != type || reply->format != sizeof(Value) * 8) {
                return {};
            }
            return {static_cast<const Value *>(xcb_get_property_value(reply.get())), reply->value_len};
        }

        std::optional<Applications> x11Applications() {
            int screenIndex{};
            const std::unique_ptr<xcb_connection_t, decltype(&xcb_disconnect)> connection{
                xcb_connect(nullptr, &screenIndex),
                xcb_disconnect};
            if (!connection || xcb_connection_has_error(connection.get())) {
                return std::nullopt;
            }
            auto *display = connection.get();
            auto screen = xcb_setup_roots_iterator(xcb_get_setup(display));
            while (screenIndex-- > 0 && screen.rem != 0) {
                xcb_screen_next(&screen);
            }
            if (screen.rem == 0) {
                return std::nullopt;
            }

            const auto clients = atom(display, "_NET_CLIENT_LIST");
            const auto state = atom(display, "_NET_WM_STATE");
            const auto skipTaskbar = atom(display, "_NET_WM_STATE_SKIP_TASKBAR");
            const auto type = atom(display, "_NET_WM_WINDOW_TYPE");
            const std::array excludedTypes{
                atom(display, "_NET_WM_WINDOW_TYPE_DESKTOP"),
                atom(display, "_NET_WM_WINDOW_TYPE_DOCK"),
                atom(display, "_NET_WM_WINDOW_TYPE_SPLASH")};
            const auto title = atom(display, "_NET_WM_NAME");
            const auto utf8 = atom(display, "UTF8_STRING");
            const auto windows = property(
                display,
                xcb_get_property(
                    display,
                    false,
                    screen.data->root,
                    clients,
                    XCB_ATOM_WINDOW,
                    0,
                    std::numeric_limits<std::uint32_t>::max()));
            if (!windows || windows->type != XCB_ATOM_WINDOW || windows->format != 32) {
                return std::nullopt;
            }
            Applications applications;
            for (const auto window : values<xcb_window_t>(windows, XCB_ATOM_WINDOW)) {
                const auto windowState = property(
                    display,
                    xcb_get_property(display, false, window, state, XCB_ATOM_ATOM, 0, 64));
                const auto states = values<xcb_atom_t>(windowState, XCB_ATOM_ATOM);
                if (!windowState || std::ranges::contains(states, skipTaskbar)) {
                    continue;
                }
                const auto windowType = property(
                    display,
                    xcb_get_property(display, false, window, type, XCB_ATOM_ATOM, 0, 1));
                const auto types = values<xcb_atom_t>(windowType, XCB_ATOM_ATOM);
                if (!types.empty() && std::ranges::contains(excludedTypes, types.front())) {
                    continue;
                }
                const auto windowClass = property(
                    display,
                    xcb_get_property(display, false, window, XCB_ATOM_WM_CLASS, XCB_ATOM_STRING, 0, 256));
                const auto classBytes = values<char>(windowClass, XCB_ATOM_STRING);
                const auto fields = std::string_view{classBytes.begin(), classBytes.end()};
                auto instance = fields.substr(0, fields.find('\0'));
                auto name = instance;
                if (instance.size() < fields.size()) {
                    auto className = fields.substr(instance.size() + 1);
                    className = className.substr(0, className.find('\0'));
                    if (!className.empty()) {
                        name = className;
                    }
                }
                if (!name.empty()) {
                    applications.try_emplace("class:" + std::string{name}, name);
                    continue;
                }
                const auto windowTitle = property(
                    display,
                    xcb_get_property(display, false, window, title, utf8, 0, 256));
                const auto nameBytes = values<char>(windowTitle, utf8);
                if (!nameBytes.empty()) {
                    applications.try_emplace("window:" + std::to_string(window), nameBytes.begin(), nameBytes.end());
                }
            }
            return xcb_connection_has_error(display) ? std::nullopt : std::optional{std::move(applications)};
        }

#ifdef ETABLI_XFW
        std::optional<Applications> waylandApplications() {
            static const auto screen = []() -> std::unique_ptr<XfwScreen, decltype(&g_object_unref)> {
                if (!gtk_init_check(nullptr, nullptr)) {
                    return {nullptr, g_object_unref};
                }
                auto *display = gdk_display_get_default();
                if (!GDK_IS_WAYLAND_DISPLAY(display)) {
                    return {nullptr, g_object_unref};
                }
                auto *connection = gdk_wayland_display_get_wl_display(display);
                bool supportsToplevels{};
                const wl_registry_listener listener{
                    [](void *data, wl_registry *, std::uint32_t, const char *interfaceName, std::uint32_t) {
                        if (std::string_view{interfaceName} == "zwlr_foreign_toplevel_manager_v1") {
                            *static_cast<bool *>(data) = true;
                        }
                    },
                    [](void *, wl_registry *, std::uint32_t) {}};
                auto *registry = wl_display_get_registry(connection);
                if (!registry) {
                    return {nullptr, g_object_unref};
                }
                wl_registry_add_listener(registry, &listener, &supportsToplevels);
                const auto result = wl_display_roundtrip(connection);
                wl_registry_destroy(registry);
                return {result >= 0 && supportsToplevels ? xfw_screen_get_default() : nullptr, g_object_unref};
            }();
            if (!screen) {
                return std::nullopt;
            }
            for (int pending = 0; pending < 32 && g_main_context_iteration(nullptr, false); ++pending) {
            }
            Applications applications;
            for (auto *entry = xfw_screen_get_windows(screen.get()); entry; entry = entry->next) {
                auto *window = XFW_WINDOW(entry->data);
                if (xfw_window_is_skip_tasklist(window)) {
                    continue;
                }
                if (auto *application = xfw_window_get_application(window)) {
                    applications.try_emplace(
                        xfw_application_get_class_id(application),
                        xfw_application_get_name(application));
                }
            }
            return applications;
        }
#endif
    }

    std::optional<std::vector<std::string>> getRunningApplications() {
        const auto *sessionType = std::getenv("XDG_SESSION_TYPE");
        const auto *waylandDisplay = std::getenv("WAYLAND_DISPLAY");
        const bool wayland = (sessionType && std::string_view{sessionType} == "wayland") ||
                             (waylandDisplay && *waylandDisplay);
        std::optional<Applications> applications;
        if (wayland) {
#ifdef ETABLI_XFW
            applications = waylandApplications();
#endif
        } else {
            applications = x11Applications();
        }
        if (!applications) {
            return std::nullopt;
        }
        std::vector<std::string> names;
        names.reserve(applications->size());
        for (auto &entry : *applications) {
            names.push_back(std::move(entry.second));
        }
        std::ranges::sort(names);
        return names;
    }
}
