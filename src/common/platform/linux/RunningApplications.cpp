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

module;
#include <unistd.h>
#include <xcb/xcb.h>
#ifdef USE_WAYLAND
#include <etabli-window-actions-client-protocol.h>
#include <wayland-client.h>
#endif

module etabli.running_applications;

import std;
import etabli.geometry_2d;
import etabli.window_handles;
#ifdef USE_WAYLAND
import etabli.platform.wayland.toplevels;
import etabli.window_backend;
#endif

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

        std::optional<Applications> x11Applications(
            WindowHandles source,
            std::vector<ExternalApplicationWindow> *external = nullptr) {
            int screenIndex{};
            const std::shared_ptr<xcb_connection_t> connection{xcb_connect(nullptr, &screenIndex), xcb_disconnect};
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
            constexpr xcb_atom_t noAtom = XCB_ATOM_NONE;
            const auto pidProperty = external ? atom(display, "_NET_WM_PID") : noAtom;
            const auto moveResize = external ? atom(display, "_NET_MOVERESIZE_WINDOW") : noAtom;
            const auto maxHorizontal = external ? atom(display, "_NET_WM_STATE_MAXIMIZED_HORZ") : noAtom;
            const auto maxVertical = external ? atom(display, "_NET_WM_STATE_MAXIMIZED_VERT") : noAtom;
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
                if (external) {
                    const auto geometryCookie = xcb_get_geometry(display, window);
                    const auto locationCookie = xcb_translate_coordinates(display, window, root, 0, 0);
                    const auto pid = property(
                        display,
                        xcb_get_property(display, false, window, pidProperty, XCB_ATOM_CARDINAL, 0, 1));
                    const auto windowTitle = property(
                        display,
                        xcb_get_property(display, false, window, title, utf8, 0, 256));
                    const std::unique_ptr<xcb_get_geometry_reply_t, decltype(&std::free)> geometry{
                        xcb_get_geometry_reply(display, geometryCookie, nullptr),
                        std::free};
                    const std::unique_ptr<xcb_translate_coordinates_reply_t, decltype(&std::free)> location{
                        xcb_translate_coordinates_reply(display, locationCookie, nullptr),
                        std::free};
                    if (geometry && location) {
                        const auto pids = values<std::uint32_t>(pid, XCB_ATOM_CARDINAL);
                        if (!pids.empty() && pids.front() == static_cast<std::uint32_t>(getpid())) {
                            continue;
                        }
                        const auto text = values<char>(windowTitle, utf8);
                        const auto maximized = std::ranges::contains(states, maxHorizontal) &&
                                               std::ranges::contains(states, maxVertical);
                        external->push_back({
                            window,
                            pids.empty() ? 0u : pids.front(),
                            {std::string{name}, std::string{instance}},
                            std::string{text.begin(), text.end()},
                            {static_cast<float>(location->dst_x),
                             static_cast<float>(location->dst_y),
                             static_cast<float>(geometry->width),
                             static_cast<float>(geometry->height)},
                            maximized,
                            [connection, window, root, moveResize, state, maxHorizontal, maxVertical, maximized](
                                Rect rect,
                                bool maximize) {
                                const auto sendMaximized = [&](bool enabled) {
                                    xcb_client_message_event_t change{};
                                    change.response_type = XCB_CLIENT_MESSAGE;
                                    change.format = 32;
                                    change.window = window;
                                    change.type = state;
                                    change.data.data32[0] = enabled ? 1u : 0u;
                                    change.data.data32[1] = maxHorizontal;
                                    change.data.data32[2] = maxVertical;
                                    change.data.data32[3] = 2;
                                    xcb_send_event(
                                        connection.get(),
                                        false,
                                        root,
                                        XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT | XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,
                                        reinterpret_cast<const char *>(&change));
                                };
                                if (maximized && !maximize) {
                                    sendMaximized(false);
                                }
                                xcb_client_message_event_t request{};
                                request.response_type = XCB_CLIENT_MESSAGE;
                                request.format = 32;
                                request.window = window;
                                request.type = moveResize;
                                request.data.data32[0] = 10u | (0xfu << 8) | (2u << 12);
                                request.data.data32[1] = static_cast<std::uint32_t>(static_cast<int>(rect.x));
                                request.data.data32[2] = static_cast<std::uint32_t>(static_cast<int>(rect.y));
                                request.data.data32[3] = static_cast<std::uint32_t>(rect.width);
                                request.data.data32[4] = static_cast<std::uint32_t>(rect.height);
                                xcb_send_event(
                                    connection.get(),
                                    false,
                                    root,
                                    XCB_EVENT_MASK_SUBSTRUCTURE_REDIRECT | XCB_EVENT_MASK_SUBSTRUCTURE_NOTIFY,
                                    reinterpret_cast<const char *>(&request));
                                if (maximize && !maximized) {
                                    sendMaximized(true);
                                }
                                return xcb_flush(connection.get()) > 0;
                            },
                        });
                    }
                    continue;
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

#ifdef USE_WAYLAND
        std::optional<std::vector<ExternalApplicationWindow>> waylandSessionWindows() {
            const std::shared_ptr<wl_display> display{wl_display_connect(nullptr), wl_display_disconnect};
            if (!display) {
                return std::nullopt;
            }
            const std::unique_ptr<wl_registry, decltype(&wl_registry_destroy)> registry{
                wl_display_get_registry(display.get()),
                wl_registry_destroy};
            if (!registry) {
                return std::nullopt;
            }
            std::unique_ptr<etabli_window_actions_manager_v1, decltype(&etabli_window_actions_manager_v1_destroy)>
                manager{nullptr, etabli_window_actions_manager_v1_destroy};
            static constexpr wl_registry_listener registryListener{
                .global =
                    [](void *data,
                       wl_registry *registry,
                       std::uint32_t name,
                       const char *interfaceName,
                       std::uint32_t version) {
                        if (version >= 4 && std::string_view{interfaceName} == "etabli_window_actions_manager_v1") {
                            static_cast<decltype(manager) *>(data)->reset(
                                static_cast<etabli_window_actions_manager_v1 *>(
                                    wl_registry_bind(registry, name, &etabli_window_actions_manager_v1_interface, 4)));
                        }
                    },
                .global_remove = [](void *, wl_registry *, std::uint32_t) {},
            };
            wl_registry_add_listener(registry.get(), &registryListener, &manager);
            if (wl_display_roundtrip(display.get()) < 0 || !manager) {
                return std::nullopt;
            }
            const std::shared_ptr<etabli_external_session_v1> session{
                etabli_window_actions_manager_v1_get_session(manager.get()),
                [display](etabli_external_session_v1 *value) {
                    if (value) {
                        etabli_external_session_v1_destroy(value);
                    }
                },
            };
            if (!session) {
                return std::nullopt;
            }
            struct Listing {
                std::vector<ExternalApplicationWindow> windows;
                std::shared_ptr<wl_display> display;
                std::shared_ptr<etabli_external_session_v1> session;
                std::exception_ptr error;
            } listing{{}, display, session};
            static constexpr etabli_external_session_v1_listener listener{
                .window =
                    [](void *data,
                       etabli_external_session_v1 *,
                       std::uint32_t id,
                       std::uint32_t pid,
                       const char *appId,
                       const char *title,
                       std::int32_t x,
                       std::int32_t y,
                       std::int32_t width,
                       std::int32_t height,
                       std::uint32_t maximized) {
                        auto &listing = *static_cast<Listing *>(data);
                        try {
                            listing.windows.push_back({
                                id,
                                pid,
                                {appId},
                                title,
                                {static_cast<float>(x),
                                 static_cast<float>(y),
                                 static_cast<float>(width),
                                 static_cast<float>(height)},
                                maximized != 0,
                                [session = listing.session, display = listing.display, id](Rect rect, bool maximize) {
                                    etabli_external_session_v1_place_window(
                                        session.get(),
                                        id,
                                        static_cast<int>(rect.x),
                                        static_cast<int>(rect.y),
                                        static_cast<int>(rect.width),
                                        static_cast<int>(rect.height),
                                        maximize);
                                    return wl_display_roundtrip(display.get()) >= 0;
                                },
                            });
                        } catch (...) {
                            listing.error = std::current_exception();
                        }
                    },
            };
            etabli_external_session_v1_add_listener(session.get(), &listener, &listing);
            etabli_external_session_v1_list_windows(session.get());
            if (wl_display_roundtrip(display.get()) < 0 || listing.error) {
                return std::nullopt;
            }
            return std::move(listing.windows);
        }

        std::optional<Applications> waylandApplications(std::string_view excludedAppId) {
            struct Listing {
                std::unique_ptr<wl_display, decltype(&wl_display_disconnect)> display{nullptr, wl_display_disconnect};
                std::unique_ptr<wl_registry, decltype(&wl_registry_destroy)> registry{nullptr, wl_registry_destroy};
                std::unique_ptr<wl_seat, decltype(&wl_seat_destroy)> seat{nullptr, wl_seat_destroy};
                std::unique_ptr<WaylandToplevels> toplevels;
                std::exception_ptr error;
                std::uint32_t seatName{};
                std::uint32_t managerName{};
            };

            const auto listing = std::make_shared<Listing>();
            listing->display.reset(wl_display_connect(nullptr));
            if (!listing->display) {
                return std::nullopt;
            }
            listing->registry.reset(wl_display_get_registry(listing->display.get()));
            if (!listing->registry) {
                return std::nullopt;
            }

            static constexpr wl_registry_listener listener{
                .global =
                    [](void *data,
                       wl_registry *registry,
                       std::uint32_t name,
                       const char *interfaceName,
                       std::uint32_t) {
                        auto &listing = *static_cast<Listing *>(data);
                        const std::string_view interface{interfaceName};
                        if (interface == "wl_seat" && !listing.seat) {
                            listing.seat.reset(
                                static_cast<wl_seat *>(wl_registry_bind(registry, name, &wl_seat_interface, 1)));
                            listing.seatName = name;
                        } else if (interface == "zwlr_foreign_toplevel_manager_v1" && !listing.toplevels) {
                            try {
                                listing.toplevels = std::make_unique<WaylandToplevels>(registry, name);
                                listing.managerName = name;
                            } catch (...) {
                                listing.error = std::current_exception();
                            }
                        }
                    },
                .global_remove =
                    [](void *data, wl_registry *, std::uint32_t name) {
                        auto &listing = *static_cast<Listing *>(data);
                        if (name == listing.seatName) {
                            listing.seat.reset();
                        }
                        if (name == listing.managerName) {
                            listing.toplevels.reset();
                        }
                    },
            };
            wl_registry_add_listener(listing->registry.get(), &listener, listing.get());
            if (wl_display_roundtrip(listing->display.get()) < 0 || !listing->toplevels ||
                wl_display_roundtrip(listing->display.get()) < 0 || !listing->toplevels ||
                !listing->toplevels->getRevision() || listing->error) {
                return std::nullopt;
            }

            listing->toplevels->checkDispatch();
            Applications applications;
            for (const SessionToplevel &window : listing->toplevels->getWindows()) {
                const auto &id = window.appId;
                if (id.empty() || id == excludedAppId) {
                    continue;
                }
                if (window.active || !applications.contains(id)) {
                    applications.insert_or_assign(
                        id,
                        RunningApplication{
                            id,
                            id,
                            [listing, managerName = listing->managerName, windowId = window.id](std::uint32_t) {
                                auto *display = listing->display.get();
                                if (wl_display_roundtrip(display) >= 0 && listing->toplevels &&
                                    listing->managerName == managerName && !listing->error) {
                                    listing->toplevels->activate(windowId, listing->seat.get());
                                    wl_display_flush(display);
                                }
                            }});
                }
            }
            return applications;
        }
#endif
    }

    std::optional<std::vector<ExternalApplicationWindow>> getExternalApplicationWindows(WindowHandles source) {
#ifdef USE_WAYLAND
        if (source.system == WindowSystem::wayland) {
            return waylandSessionWindows();
        }
#endif
        std::vector<ExternalApplicationWindow> windows;
        if (source.system != WindowSystem::x11 || !x11Applications(source, &windows)) {
            return std::nullopt;
        }
        return windows;
    }

    std::optional<std::vector<RunningApplication>> getRunningApplications(
        WindowHandles source,
        [[maybe_unused]] std::string_view sourceAppId) {
        std::optional<Applications> applications;
        if (source.system == WindowSystem::wayland) {
#ifdef USE_WAYLAND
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
