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

#include <gio/gio.h>
#include <unistd.h>

module etabli.app.session_actions;

import std;
#ifdef ETABLI_SESSION_LOCK
import etabli.locale;
import etabli.native_window;
import etabli.window_backend;
#endif

namespace etabli {
    namespace {
        constexpr auto loginService = "org.freedesktop.login1";
        constexpr auto loginManager = "org.freedesktop.login1.Manager";
        constexpr auto loginPath = "/org/freedesktop/login1";
        constexpr auto displayManager = "org.freedesktop.DisplayManager";
        constexpr auto displaySeat = "org.freedesktop.DisplayManager.Seat";
        constexpr auto xfcePath = "/org/xfce/SessionManager";
        constexpr auto xfceInterface = "org.xfce.Session.Manager";

        struct PowerAction {
            SessionAction action;
            const char *check;
            const char *method;
            const char *xfceCheck;
            const char *xfceMethod;
        };

        constexpr std::array powerActions{
            PowerAction{SessionAction::RESTART, "CanReboot", "Reboot", "CanRestart", "Restart"},
            PowerAction{SessionAction::POWER_OFF, "CanPowerOff", "PowerOff", "CanShutdown", "Shutdown"},
            PowerAction{SessionAction::SUSPEND, "CanSuspend", "Suspend", "CanSuspend", "Suspend"},
            PowerAction{SessionAction::HIBERNATE, "CanHibernate", "Hibernate", "CanHibernate", "Hibernate"},
            PowerAction{SessionAction::HYBRID_SLEEP, "CanHybridSleep", "HybridSleep", "CanHybridSleep", "HybridSleep"},
        };

        using Connection = std::unique_ptr<GDBusConnection, decltype(&g_object_unref)>;
        using Reply = std::unique_ptr<GVariant, decltype(&g_variant_unref)>;

        Reply call(
            GDBusConnection *bus,
            const char *service,
            const char *path,
            const char *interfaceName,
            const char *method,
            GVariant *arguments = nullptr,
            const GVariantType *replyType = nullptr,
            int timeout = 1000,
            GError **error = nullptr) {
            return {
                g_dbus_connection_call_sync(
                    bus,
                    service,
                    path,
                    interfaceName,
                    method,
                    arguments,
                    replyType,
                    G_DBUS_CALL_FLAGS_NONE,
                    timeout,
                    nullptr,
                    error),
                g_variant_unref};
        }

        std::string sessionPath(GDBusConnection *bus) {
            const auto *session = g_getenv("XDG_SESSION_ID");
            const auto path = session && *session ? call(
                                                        bus,
                                                        loginService,
                                                        loginPath,
                                                        loginManager,
                                                        "GetSession",
                                                        g_variant_new("(s)", session),
                                                        G_VARIANT_TYPE("(o)"))
                                                  : call(
                                                        bus,
                                                        loginService,
                                                        loginPath,
                                                        loginManager,
                                                        "GetSessionByPID",
                                                        g_variant_new("(u)", static_cast<guint32>(getpid())),
                                                        G_VARIANT_TYPE("(o)"));
            if (!path) {
                return {};
            }
            const char *objectPath{};
            g_variant_get(path.get(), "(&o)", &objectPath);
            return objectPath;
        }

        const char *seatPath() {
            const auto *path = g_getenv("XDG_SEAT_PATH");
            return path && g_variant_is_object_path(path) ? path : nullptr;
        }

        bool hasOwner(
            GDBusConnection *bus,
            const char *service) {
            const auto reply = call(
                bus,
                "org.freedesktop.DBus",
                "/org/freedesktop/DBus",
                "org.freedesktop.DBus",
                "NameHasOwner",
                g_variant_new("(s)", service),
                G_VARIANT_TYPE("(b)"));
            gboolean owned{};
            if (reply) {
                g_variant_get(reply.get(), "(b)", &owned);
            }
            return owned;
        }

        const char *xfceService() {
            const auto *custom = g_getenv("XFCE4_SESSION_DBUS_BUS_NAME");
            return custom && g_dbus_is_name(custom) ? custom : "org.xfce.SessionManager";
        }
    }

    std::vector<SessionAction> getAvailableSessionActions(SessionMode mode) {
        if (mode == SessionMode::NESTED) {
            return {SessionAction::LOGOUT};
        }

        const Connection sessionBus{
            mode == SessionMode::APPLICATION ? g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, nullptr) : nullptr,
            g_object_unref};
        const auto *xfce = xfceService();
        const auto hasXfce = sessionBus && hasOwner(sessionBus.get(), xfce);
        const Connection bus{g_bus_get_sync(G_BUS_TYPE_SYSTEM, nullptr, nullptr), g_object_unref};
        std::vector<SessionAction> actions;
        if (mode == SessionMode::LOGIN || hasXfce || (bus && !sessionPath(bus.get()).empty())) {
            actions.push_back(SessionAction::LOGOUT);
        }
#ifdef ETABLI_SESSION_LOCK
        if (mode == SessionMode::LOGIN) {
            actions.push_back(SessionAction::LOCK);
        }
#endif
        for (const auto &power : powerActions) {
            if (hasXfce) {
                const auto reply = call(
                    sessionBus.get(),
                    xfce,
                    xfcePath,
                    xfceInterface,
                    power.xfceCheck,
                    nullptr,
                    G_VARIANT_TYPE("(b)"));
                gboolean permitted{};
                if (reply) {
                    g_variant_get(reply.get(), "(b)", &permitted);
                }
                if (permitted) {
                    actions.push_back(power.action);
                }
            } else if (bus) {
                const auto reply = call(
                    bus.get(),
                    loginService,
                    loginPath,
                    loginManager,
                    power.check,
                    nullptr,
                    G_VARIANT_TYPE("(s)"));
                if (reply) {
                    const char *result{};
                    g_variant_get(reply.get(), "(&s)", &result);
                    const std::string_view capability{result};
                    if (capability == "yes" || capability == "challenge") {
                        actions.push_back(power.action);
                    }
                }
            }
        }
        if (bus && seatPath() && hasOwner(bus.get(), displayManager)) {
            actions.push_back(SessionAction::SWITCH_USER);
        }
        return actions;
    }

    std::string getSessionUserName() {
        const std::string_view name{g_get_real_name()};
        return name.empty() || name == "Unknown" ? g_get_user_name() : std::string{name};
    }

    std::optional<std::string> performSessionAction(
        SessionAction action,
        SessionMode mode) {
        if (mode == SessionMode::NESTED || (mode == SessionMode::LOGIN && action == SessionAction::LOGOUT)) {
            return std::string{};
        }

        if (action == SessionAction::LOCK) {
#ifdef ETABLI_SESSION_LOCK
            if (mode == SessionMode::LOGIN) {
                switch (NativeWindow::requestSessionLock()) {
                case SessionLockResult::LOCKED:
                    return {};
                case SessionLockResult::REJECTED:
                    return _T("etabli_lock_rejected");
                case SessionLockResult::COMPOSITOR_UNAVAILABLE:
                    return _T("etabli_lock_compositor_unavailable");
                case SessionLockResult::CONNECTION_FAILED:
                    return _T("etabli_lock_connection_failed");
                case SessionLockResult::NO_RESPONSE:
                    return _T("etabli_lock_no_response");
                case SessionLockResult::LOCKER_UNAVAILABLE:
                    return _T("etabli_lock_locker_unavailable");
                case SessionLockResult::SURFACE_UNAVAILABLE:
                    return _T("etabli_lock_surface_unavailable");
                case SessionLockResult::PRESENTATION_TIMEOUT:
                    return _T("etabli_lock_presentation_timeout");
                case SessionLockResult::RENDER_FAILED:
                    return _T("etabli_lock_render_failed");
                case SessionLockResult::LOCKER_DISCONNECTED:
                    return _T("etabli_lock_locker_disconnected");
                }
            }
#endif
            return std::string{};
        }

        GError *error{};
        const Connection sessionBus{
            mode == SessionMode::APPLICATION ? g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, nullptr) : nullptr,
            g_object_unref};
        const auto *xfce = xfceService();
        const auto power = std::ranges::find(powerActions, action, &PowerAction::action);
        if (sessionBus && hasOwner(sessionBus.get(), xfce)) {
            auto method = "SwitchUser";
            GVariant *arguments{};
            if (action == SessionAction::LOGOUT) {
                method = "Logout";
                arguments = g_variant_new("(bb)", FALSE, FALSE);
            } else if (power != powerActions.end()) {
                method = power->xfceMethod;
                if (endsSession(action)) {
                    arguments = g_variant_new("(b)", FALSE);
                }
            }
            if (call(sessionBus.get(), xfce, xfcePath, xfceInterface, method, arguments, nullptr, 120000, &error)) {
                return {};
            }
            const std::unique_ptr<GError, decltype(&g_error_free)> failure{error, g_error_free};
            return failure ? std::string{failure->message} : std::string{};
        }

        const Connection bus{g_bus_get_sync(G_BUS_TYPE_SYSTEM, nullptr, &error), g_object_unref};
        if (bus) {
            Reply reply{nullptr, g_variant_unref};
            if (action == SessionAction::LOGOUT) {
                const auto path = sessionPath(bus.get());
                if (!path.empty()) {
                    reply = call(
                        bus.get(),
                        loginService,
                        path.c_str(),
                        "org.freedesktop.login1.Session",
                        "Terminate",
                        nullptr,
                        nullptr,
                        10000,
                        &error);
                }
            } else if (action == SessionAction::SWITCH_USER) {
                if (const auto *path = seatPath()) {
                    reply = call(
                        bus.get(),
                        displayManager,
                        path,
                        displaySeat,
                        "SwitchToGreeter",
                        nullptr,
                        nullptr,
                        10000,
                        &error);
                }
            } else if (power != powerActions.end()) {
                reply = call(
                    bus.get(),
                    loginService,
                    loginPath,
                    loginManager,
                    power->method,
                    g_variant_new("(b)", TRUE),
                    nullptr,
                    120000,
                    &error);
            }
            if (reply) {
                return {};
            }
        }
        const std::unique_ptr<GError, decltype(&g_error_free)> failure{error, g_error_free};
        return failure ? std::string{failure->message} : std::string{};
    }
}
