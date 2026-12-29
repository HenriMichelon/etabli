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
import etabli.window_handles;

namespace etabli {
    namespace {
        using Applications = std::map<std::string, RunningApplication>;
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

        std::optional<Applications> x11Applications(WindowHandles source) {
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

            const auto root = screen.data->root;
            auto *activationConnection = static_cast<xcb_connection_t *>(source.connection);
            const auto sourceWindow = source.x11Window;
            const auto activeWindow = atom(display, "_NET_ACTIVE_WINDOW");
            const auto state = atom(display, "_NET_WM_STATE");
            const auto skipTaskbar = atom(display, "_NET_WM_STATE_SKIP_TASKBAR");
            const auto type = atom(display, "_NET_WM_WINDOW_TYPE");
            const std::array excludedTypes{
                atom(display, "_NET_WM_WINDOW_TYPE_DESKTOP"),
                atom(display, "_NET_WM_WINDOW_TYPE_DOCK"),
                atom(display, "_NET_WM_WINDOW_TYPE_SPLASH")};
            const auto title = atom(display, "_NET_WM_NAME");
            const auto utf8 = atom(display, "UTF8_STRING");
            const auto readWindows = [&](std::string_view propertyName) {
                return property(
                    display,
                    xcb_get_property(
                        display,
                        false,
                        root,
                        atom(display, propertyName),
                        XCB_ATOM_WINDOW,
                        0,
                        std::numeric_limits<std::uint32_t>::max()));
            };
            auto windows = readWindows("_NET_CLIENT_LIST_STACKING");
            const auto stacked = windows && windows->type == XCB_ATOM_WINDOW && windows->format == 32;
            if (!stacked) {
                windows = readWindows("_NET_CLIENT_LIST");
            }
            if (!windows || windows->type != XCB_ATOM_WINDOW || windows->format != 32) {
                return std::nullopt;
            }
            Applications applications;
            const auto clients = values<xcb_window_t>(windows, XCB_ATOM_WINDOW);
            for (std::size_t index = 0; index < clients.size(); ++index) {
                const auto window = clients[stacked ? clients.size() - index - 1 : index];
                if (window == sourceWindow) {
                    continue;
                }
                const auto activate =
                    [activationConnection, root, activeWindow, window, sourceWindow](std::uint32_t timestamp) {
                        xcb_client_message_event_t event{};
                        event.response_type = XCB_CLIENT_MESSAGE;
                        event.format = 32;
                        event.window = window;
                        event.type = activeWindow;
                        event.data.data32[0] = 2;
                        event.data.data32[1] = timestamp;
                        event.data.data32[2] = sourceWindow;
                        xcb_send_event(
                            activationConnection,
                            false,
                            root,
                            XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT | XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,
                            reinterpret_cast<const char *>(&event));
                        xcb_flush(activationConnection);
                    };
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
                    const auto id = "class:" + std::string{name};
                    applications.try_emplace(id, RunningApplication{id, std::string{name}, activate});
                    continue;
                }
                const auto windowTitle = property(
                    display,
                    xcb_get_property(display, false, window, title, utf8, 0, 256));
                const auto nameBytes = values<char>(windowTitle, utf8);
                if (!nameBytes.empty()) {
                    const auto id = "window:" + std::to_string(window);
                    applications.try_emplace(
                        id,
                        RunningApplication{id, std::string{nameBytes.begin(), nameBytes.end()}, activate});
                }
            }
            return xcb_connection_has_error(display) ? std::nullopt : std::optional{std::move(applications)};
        }

#ifdef ETABLI_XFW
        template <typename Activate>
        bool activateWaylandWindow(
            Activate activate,
            XfwWindow *window) {
            if constexpr (std::is_invocable_v<Activate, XfwWindow *, std::nullptr_t, guint64, GError **>) {
                return activate(window, nullptr, 0, nullptr);
            } else {
                return activate(window, 0, nullptr);
            }
        }

        std::optional<Applications> waylandApplications(std::string_view excludedAppId) {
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
                    const std::string id = xfw_application_get_class_id(application);
                    if (!excludedAppId.empty() && id == excludedAppId) {
                        continue;
                    }
                    const auto active = window == xfw_screen_get_active_window(screen.get());
                    if (active || !applications.contains(id)) {
                        const std::shared_ptr<XfwWindow> target{
                            static_cast<XfwWindow *>(g_object_ref(window)),
                            g_object_unref};
                        applications.insert_or_assign(
                            id,
                            RunningApplication{id, xfw_application_get_name(application), [target](std::uint32_t) {
                                                   if (activateWaylandWindow(xfw_window_activate, target.get())) {
                                                       gdk_display_flush(gdk_display_get_default());
                                                   }
                                               }});
                    }
                }
            }
            return applications;
        }
#endif
    }

    std::optional<std::vector<RunningApplication>> getRunningApplications(
        WindowHandles source,
        [[maybe_unused]] std::string_view sourceAppId) {
        std::optional<Applications> applications;
        if (source.system == WindowSystem::wayland) {
#ifdef ETABLI_XFW
            applications = waylandApplications(sourceAppId);
#endif
        } else if (source.system == WindowSystem::x11) {
            applications = x11Applications(source);
        }
        if (!applications) {
            return std::nullopt;
        }
        std::vector<RunningApplication> entries;
        entries.reserve(applications->size());
        for (auto &entry : *applications) {
            entries.push_back(std::move(entry.second));
        }
        std::ranges::stable_sort(entries, {}, &RunningApplication::name);
        return entries;
    }
}
