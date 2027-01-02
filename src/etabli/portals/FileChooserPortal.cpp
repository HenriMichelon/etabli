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
#ifdef __linux__
#include <gio/gio.h>
#endif

module etabli.app.file_chooser_portal;

#ifdef __linux__
import std;
import etabli.app.theme;
import etabli.app.keymap;
import etabli.geometry_2d;
import etabli.types;
import etabli.log;
import etabli.native_window;
import etabli.renderers.vector_2d;
import etabli.ui.core;
import etabli.app.preferences;
import etabli.ui.dialog;
import etabli.ui.file_chooser_dialog;
import etabli.ui.floating_window;
import etabli.window_backend;
import etabli.window_event;

namespace etabli {

    namespace {

        constexpr char PORTAL_NAME[]{"org.freedesktop.portal.Desktop"};
        constexpr char BACKEND_NAME[]{"org.freedesktop.impl.portal.desktop.etabli"};
        constexpr char PORTAL_PATH[]{"/org/freedesktop/portal/desktop"};
        constexpr char REQUEST_INTERFACE[]{"org.freedesktop.impl.portal.Request"};
        constexpr unsigned ACCEPTED{0};
        constexpr unsigned CANCELLED{1};
        constexpr unsigned FAILED{2};

        constexpr char INTERFACES[]{R"xml(
<node>
  <interface name="org.freedesktop.impl.portal.FileChooser">
    <property name="version" type="u" access="read"/>
    <method name="OpenFile">
      <arg type="o" direction="in"/><arg type="s" direction="in"/>
      <arg type="s" direction="in"/><arg type="s" direction="in"/>
      <arg type="a{sv}" direction="in"/>
      <arg type="u" direction="out"/><arg type="a{sv}" direction="out"/>
    </method>
    <method name="SaveFile">
      <arg type="o" direction="in"/><arg type="s" direction="in"/>
      <arg type="s" direction="in"/><arg type="s" direction="in"/>
      <arg type="a{sv}" direction="in"/>
      <arg type="u" direction="out"/><arg type="a{sv}" direction="out"/>
    </method>
    <method name="SaveFiles">
      <arg type="o" direction="in"/><arg type="s" direction="in"/>
      <arg type="s" direction="in"/><arg type="s" direction="in"/>
      <arg type="a{sv}" direction="in"/>
      <arg type="u" direction="out"/><arg type="a{sv}" direction="out"/>
    </method>
  </interface>
  <interface name="org.freedesktop.impl.portal.Request">
    <property name="version" type="u" access="read"/>
    <method name="Close"/>
    <signal name="Created"/>
  </interface>
</node>
)xml"};

        using Variant = std::unique_ptr<GVariant, decltype(&g_variant_unref)>;

        Variant lookup(
            GVariant *options,
            const char *name,
            const GVariantType *type) {
            return {g_variant_lookup_value(options, name, type), g_variant_unref};
        }

        std::string optionString(
            GVariant *options,
            const char *name) {
            const char *value = "";
            g_variant_lookup(options, name, "&s", &value);
            return value;
        }

        std::string optionPath(
            GVariant *options,
            const char *name) {
            const char *value = "";
            g_variant_lookup(options, name, "^&ay", &value);
            return value;
        }

        bool optionBool(
            GVariant *options,
            const char *name,
            const bool fallback = false) {
            gboolean value = fallback;
            g_variant_lookup(options, name, "b", &value);
            return value;
        }

        bool isFilename(const std::filesystem::path &path) {
            return !path.empty() && !path.has_root_path() && !path.has_parent_path() && path != "." && path != "..";
        }

        bool matchesFilter(
            GVariant *filter,
            const std::filesystem::path &path) {
            const Variant rules{g_variant_get_child_value(filter, 1), g_variant_unref};
            GVariantIter iter;
            g_variant_iter_init(&iter, rules.get());
            unsigned kind;
            const char *pattern;
            const auto name = path.filename().string();
            std::unique_ptr<char, decltype(&g_free)> contentType{nullptr, g_free};
            while (g_variant_iter_next(&iter, "(u&s)", &kind, &pattern)) {
                if (kind == 0 && g_pattern_match_simple(pattern, name.c_str())) {
                    return true;
                }
                if (kind == 1) {
                    if (!contentType) {
                        contentType.reset(g_content_type_guess(path.c_str(), nullptr, 0, nullptr));
                    }
                    const std::unique_ptr<char, decltype(&g_free)> expected{
                        g_content_type_from_mime_type(pattern),
                        g_free};
                    if (expected && contentType && g_content_type_is_a(contentType.get(), expected.get())) {
                        return true;
                    }
                }
            }
            return false;
        }

        std::vector<std::string> batchPaths(
            const std::filesystem::path &directory,
            const std::vector<std::filesystem::path> &names) {
            std::unordered_set<std::string> used;
            std::vector<std::string> paths;
            for (const auto &name : names) {
                auto path = directory / name;
                unsigned suffix = 1;
                while (true) {
                    std::error_code error;
                    const auto status = std::filesystem::symlink_status(path, error);
                    if (status.type() == std::filesystem::file_type::not_found) {
                        if (used.insert(path.native()).second) {
                            break;
                        }
                    } else if (error) {
                        return {};
                    }
                    path = directory /
                           (name.stem().string() + " (" + std::to_string(suffix++) + ")" + name.extension().string());
                }
                paths.push_back(path.native());
            }
            return paths;
        }

    }

    struct FileChooserPortal::Impl {
        struct Request {
            GDBusMethodInvocation *invocation{};
            guint registration{};
            std::vector<std::filesystem::path> filenames;
            std::shared_ptr<GVariant> filter;
            std::weak_ptr<ui::FileChooserDialog> dialog;
            std::unique_ptr<NativeWindow> window;
        };

        GMainContext *context{g_main_context_new()};
        GDBusConnection *connection{};
        GDBusNodeInfo *interfaces{};
        guint registration{};
        guint busName{};
        guint portalWatch{};
        std::string portalOwner;
        NativeWindowConfiguration configuration;
        const theme::Theme &appearance;
        const ui::Window &desktop;
        std::map<std::string, Request, std::less<>> requests;

        Impl(
            const NativeWindowConfiguration &configuration,
            const theme::Theme &appearance,
            const ui::Window &desktop)
            : configuration(configuration),
              appearance(appearance),
              desktop(desktop) {
            GError *error = nullptr;
            g_main_context_push_thread_default(context);
            connection = g_bus_get_sync(G_BUS_TYPE_SESSION, nullptr, &error);
            if (connection) {
                interfaces = g_dbus_node_info_new_for_xml(INTERFACES, &error);
                if (interfaces) {
                    registration = g_dbus_connection_register_object(
                        connection,
                        PORTAL_PATH,
                        interfaces->interfaces[0],
                        &chooserVtable,
                        this,
                        nullptr,
                        &error);
                }
                if (registration) {
                    portalWatch = g_bus_watch_name_on_connection(
                        connection,
                        PORTAL_NAME,
                        G_BUS_NAME_WATCHER_FLAGS_NONE,
                        [](GDBusConnection *, const gchar *, const gchar *owner, gpointer self) {
                            static_cast<Impl *>(self)->portalOwner = owner;
                        },
                        [](GDBusConnection *, const gchar *, gpointer self) {
                            auto &backend = *static_cast<Impl *>(self);
                            backend.portalOwner.clear();
                            for (auto &[path, request] : backend.requests) {
                                backend.cancel(request);
                            }
                        },
                        this,
                        nullptr);
                    busName = g_bus_own_name_on_connection(
                        connection,
                        BACKEND_NAME,
                        G_BUS_NAME_OWNER_FLAGS_NONE,
                        nullptr,
                        nullptr,
                        nullptr,
                        nullptr);
                }
            }
            g_main_context_pop_thread_default(context);
            if (error) {
                Log::warning("Could not register the Établi FileChooser backend: ", error->message);
                g_error_free(error);
            }
        }

        ~Impl() {
            if (portalWatch) {
                g_bus_unwatch_name(portalWatch);
            }
            for (auto &[path, request] : requests) {
                cancel(request);
                if (request.window) {
                    request.window->close();
                }
            }
            requests.clear();
            if (registration) {
                g_dbus_connection_unregister_object(connection, registration);
            }
            if (busName) {
                g_bus_unown_name(busName);
            }
            if (interfaces) {
                g_dbus_node_info_unref(interfaces);
            }
            if (connection) {
                g_object_unref(connection);
            }
            g_main_context_unref(context);
        }

        static GVariant *version(
            GDBusConnection *,
            const gchar *,
            const gchar *,
            const gchar *interfaceName,
            const gchar *,
            GError **,
            gpointer) {
            return g_variant_new_uint32(std::string_view{interfaceName} == REQUEST_INTERFACE ? 2 : 4);
        }

        static void open(
            GDBusConnection *,
            const gchar *sender,
            const gchar *,
            const gchar *,
            const gchar *method,
            GVariant *parameters,
            GDBusMethodInvocation *invocation,
            gpointer data) {
            auto &self = *static_cast<Impl *>(data);
            if (self.portalOwner != sender) {
                g_dbus_method_invocation_return_error_literal(
                    invocation,
                    G_DBUS_ERROR,
                    G_DBUS_ERROR_ACCESS_DENIED,
                    "Only the desktop portal can use this backend");
                return;
            }

            const char *handle;
            const char *appId;
            const char *parent;
            const char *title;
            GVariant *rawOptions;
            g_variant_get(parameters, "(&o&s&s&s@a{sv})", &handle, &appId, &parent, &title, &rawOptions);
            const Variant options{rawOptions, g_variant_unref};
            try {
                self.openRequest(method, handle, title, options.get(), invocation);
            } catch (const std::exception &error) {
                Log::warning("Could not open the Établi file chooser: ", error.what());
                const auto request = self.requests.find(handle);
                if (request != self.requests.end() && request->second.invocation) {
                    self.complete(request->second, FAILED);
                } else {
                    GVariantBuilder results;
                    g_variant_builder_init(&results, G_VARIANT_TYPE_VARDICT);
                    g_dbus_method_invocation_return_value(invocation, g_variant_new("(ua{sv})", FAILED, &results));
                }
            }
        }

        static void close(
            GDBusConnection *,
            const gchar *sender,
            const gchar *object,
            const gchar *,
            const gchar *,
            GVariant *,
            GDBusMethodInvocation *invocation,
            gpointer data) {
            auto &self = *static_cast<Impl *>(data);
            if (self.portalOwner != sender) {
                g_dbus_method_invocation_return_error_literal(
                    invocation,
                    G_DBUS_ERROR,
                    G_DBUS_ERROR_ACCESS_DENIED,
                    "Only the desktop portal can close this request");
                return;
            }
            g_dbus_method_invocation_return_value(invocation, nullptr);
            if (const auto request = self.requests.find(object); request != self.requests.end()) {
                self.cancel(request->second);
            }
        }

        static constexpr GDBusInterfaceVTable chooserVtable{.method_call = open, .get_property = version};
        static constexpr GDBusInterfaceVTable requestVtable{.method_call = close, .get_property = version};

        void openRequest(
            const std::string_view method,
            const std::string &handle,
            const char *title,
            GVariant *options,
            GDBusMethodInvocation *invocation) {
            if (requests.contains(handle)) {
                g_dbus_method_invocation_return_error_literal(
                    invocation,
                    G_DBUS_ERROR,
                    G_DBUS_ERROR_INVALID_ARGS,
                    "The request already exists");
                return;
            }

            auto &request = requests.try_emplace(handle).first->second;
            request.invocation = invocation;
            request.registration = g_dbus_connection_register_object(
                connection,
                handle.c_str(),
                interfaces->interfaces[1],
                &requestVtable,
                this,
                nullptr,
                nullptr);
            if (!request.registration) {
                complete(request, FAILED);
                return;
            }
            g_dbus_connection_emit_signal(
                connection,
                portalOwner.c_str(),
                handle.c_str(),
                REQUEST_INTERFACE,
                "Created",
                nullptr,
                nullptr);

            const bool save = method == "SaveFile";
            const bool batch = method == "SaveFiles";
            const bool directory = batch || (!save && optionBool(options, "directory"));
            const auto action = save        ? ui::FileChooserAction::SAVE_FILE
                                : directory ? ui::FileChooserAction::OPEN_DIRECTORY
                                            : ui::FileChooserAction::OPEN_FILE;
            auto location = optionPath(options, "current_folder");
            auto filename = optionString(options, "current_name");
            if (save) {
                const std::filesystem::path currentFile = optionPath(options, "current_file");
                if (!currentFile.empty()) {
                    if (location.empty()) {
                        location = currentFile.parent_path().native();
                    }
                    if (filename.empty()) {
                        filename = currentFile.filename().native();
                    }
                }
            }
            if (batch) {
                const auto files = lookup(options, "files", G_VARIANT_TYPE("aay"));
                if (files) {
                    GVariantIter iter;
                    g_variant_iter_init(&iter, files.get());
                    const char *name;
                    while (g_variant_iter_next(&iter, "^&ay", &name)) {
                        if (!isFilename(name)) {
                            complete(request, FAILED);
                            return;
                        }
                        request.filenames.emplace_back(name);
                    }
                }
                if (request.filenames.empty()) {
                    complete(request, FAILED);
                    return;
                }
            }

            ui::OpenFileDialogOptions labels;
            labels.iconThemeId = appearance.getIconThemeId();
            labels.cursorThemeId = appearance.getCursorThemeId();
            labels.viewPreferences = EtabliPreferences{}.getFileChooserStore();
            labels.openOnDoubleClick = [] { return EtabliPreferences{}.getOpenOnDoubleClick(); };
            const auto acceptLabel = optionString(options, "accept_label");
            if (!acceptLabel.empty()) {
                labels.selectLabel = acceptLabel;
                labels.saveLabel = acceptLabel;
            }
            const auto filter = lookup(options, "current_filter", G_VARIANT_TYPE("(sa(us))"));
            const auto filters = lookup(options, "filters", G_VARIANT_TYPE("a(sa(us))"));
            const auto dialog = std::make_shared<ui::FileChooserDialog>(
                desktop,
                labels,
                [this, handle](const std::string &path) {
                    reply(handle, path.empty() ? std::vector<std::string>{} : std::vector<std::string>{path});
                },
                std::vector<ui::OpenFileDialog::Filter>{},
                location,
                title,
                action,
                filename);
            if (method == "OpenFile") {
                dialog->setToggleHiddenFilesShortcut([](const Key &key) {
                    return Keymap::instance().match(ShortcutContext::FILES, key) ==
                           ShortcutCommand::TOGGLE_HIDDEN_FILES;
                });
            }
            if (method == "OpenFile" && optionBool(options, "multiple")) {
                dialog->setMultipleSelection([this, handle](const auto &paths) { reply(handle, paths); });
            }
            if (!directory) {
                if (filter) {
                    request.filter = {g_variant_ref(filter.get()), g_variant_unref};
                } else if (filters && g_variant_n_children(filters.get()) > 0) {
                    request.filter = {g_variant_get_child_value(filters.get(), 0), g_variant_unref};
                }
                if (request.filter) {
                    dialog->setFileFilter(
                        [active = request.filter](const auto &path) { return matchesFilter(active.get(), path); });
                }
            }

            auto config = configuration;
            config.title = title;
            config.role = NativeWindowRole::TOPLEVEL;
            config.mode = NativeWindowMode::NORMAL;
            config.resizable = dialog->isResizable();
            config.paceWaylandFrames = false;
            config.popupParent = nullptr;
            const auto pixelSize = desktop.getRenderer().getPixelSize();
            dialog->setNativeResizeScale(pixelSize);
            const auto canvasHeight = dialog->getHeight();
            config.size.width = std::max(1, static_cast<int>(std::lround(dialog->getWidth() / pixelSize.x)));
            config.size.height = std::max(1, static_cast<int>(std::lround(canvasHeight / pixelSize.y)));
            config.rendererConfiguration.canvasHeight = canvasHeight;
            config.rendererConfiguration.canvasUnitsPerPixel = canvasHeight / config.size.height;
            request.window = std::make_unique<NativeWindow>(config);
            request.dialog = dialog;
            auto &native = *request.window;
            native.setUiDefaultStyle(appearance.createStyle());
            native.setUiDefaultFontScale(appearance.getFontScale());
            if (const auto threshold = appearance.getFontSdfThreshold()) {
                native.setUiDefaultFontSdfThreshold(*threshold);
            }
            native.setUiDefaultFontSdfEdgeWidth(appearance.getFontSdfEdgeWidth());
            dialog->inheritStyle(desktop);
            dialog->useNativeFrame();
            native.fitUiWindowToCanvas(dialog);
            native.addUiWindow(dialog);
            native.setCloseRequestHandler([this, handle] {
                if (const auto request = requests.find(handle); request != requests.end()) {
                    cancel(request->second);
                }
            });
            dialog->show();
            native.activateUiWindow(dialog);
            native.activateFrom(desktop.getNativeWindow());
        }

        void cancel(Request &request) {
            if (request.invocation) {
                complete(request, CANCELLED);
                if (const auto dialog = request.dialog.lock()) {
                    dialog->cancel();
                }
            }
        }

        void reply(
            const std::string &handle,
            const std::vector<std::string> &selection) {
            const auto found = requests.find(handle);
            if (found == requests.end() || !found->second.invocation) {
                return;
            }
            auto &request = found->second;
            if (selection.empty()) {
                complete(request, CANCELLED);
            } else if (request.filenames.empty()) {
                complete(request, ACCEPTED, selection);
            } else {
                const auto paths = batchPaths(selection.front(), request.filenames);
                complete(request, paths.empty() ? FAILED : ACCEPTED, paths);
            }
        }

        void complete(
            Request &request,
            unsigned response,
            const std::vector<std::string> &paths = {}) {
            GVariantBuilder results;
            g_variant_builder_init(&results, G_VARIANT_TYPE_VARDICT);
            if (response == ACCEPTED) {
                GVariantBuilder uris;
                g_variant_builder_init(&uris, G_VARIANT_TYPE_STRING_ARRAY);
                for (const auto &path : paths) {
                    const std::unique_ptr<char, decltype(&g_free)> uri{
                        g_filename_to_uri(path.c_str(), nullptr, nullptr),
                        g_free};
                    if (!uri) {
                        response = FAILED;
                        break;
                    }
                    g_variant_builder_add(&uris, "s", uri.get());
                }
                if (response == ACCEPTED) {
                    g_variant_builder_add(&results, "{sv}", "uris", g_variant_builder_end(&uris));
                    if (request.filter) {
                        g_variant_builder_add(&results, "{sv}", "current_filter", request.filter.get());
                    }
                } else {
                    g_variant_builder_clear(&uris);
                }
            }
            if (request.registration) {
                g_dbus_connection_unregister_object(connection, std::exchange(request.registration, 0));
            }
            auto *invocation = std::exchange(request.invocation, nullptr);
            g_dbus_method_invocation_return_value(invocation, g_variant_new("(ua{sv})", response, &results));
        }
    };

    FileChooserPortal::FileChooserPortal(
        const NativeWindowConfiguration &configuration,
        const theme::Theme &appearance,
        const ui::Window &desktop)
        : impl(
              std::make_unique<Impl>(
                  configuration,
                  appearance,
                  desktop)) {}

    FileChooserPortal::~FileChooserPortal() = default;

    void FileChooserPortal::process() {
        g_main_context_push_thread_default(impl->context);
        for (int count = 0; count < 32 && g_main_context_iteration(impl->context, FALSE); ++count) {
        }
        g_main_context_pop_thread_default(impl->context);
    }

    void FileChooserPortal::appendWindows(std::vector<NativeWindow *> &windows) {
        for (auto request = impl->requests.begin(); request != impl->requests.end();) {
            if (!request->second.invocation) {
                if (request->second.window) {
                    request->second.window->close();
                }
                request = impl->requests.erase(request);
            } else {
                if (request->second.window) {
                    windows.push_back(request->second.window.get());
                }
                ++request;
            }
        }
    }

}
#endif
