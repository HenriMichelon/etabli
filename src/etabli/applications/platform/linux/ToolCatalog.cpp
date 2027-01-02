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
#include <gio/gdesktopappinfo.h>

module etabli.app.applications.tool_catalog;

import std;
import etabli.app.applications.application_icon_resolver;
import etabli.app.applications.xdg_menu;

namespace etabli {
    namespace {
        struct MenuResources {
            const ApplicationIconResolver icons;

            void appendApplication(
                std::vector<DesktopEntry> &entries,
                GDesktopAppInfo *app,
                const char *id,
                const std::string &parent) const {
                auto *info = G_APP_INFO(app);
                const auto *filename = g_desktop_app_info_get_filename(app);
                if (!id || !filename) {
                    return;
                }
                const auto *description = g_app_info_get_description(info);
                entries.push_back(
                    {DesktopEntryKind::TOOL,
                     id,
                     g_app_info_get_display_name(info),
                     icons.resolve(g_app_info_get_icon(info)),
                     filename,
                     parent,
                     {},
                     description ? description : ""});
            }
        };
    }

    std::filesystem::path ToolCatalog::getUserLauncherDirectory() {
        return std::filesystem::path{g_get_user_data_dir()} / "applications";
    }

    std::vector<std::filesystem::path> ToolCatalog::getWatchDirectories() {
        std::vector<std::filesystem::path> directories;
        const auto appendDataDirectories = [&directories](const std::filesystem::path &root) {
            directories.push_back(root / "applications");
            directories.push_back(root / "desktop-directories");
        };
        appendDataDirectories(g_get_user_data_dir());
        for (auto directory = g_get_system_data_dirs(); *directory; ++directory) {
            appendDataDirectories(*directory);
        }
        directories.push_back(std::filesystem::path{g_get_user_config_dir()} / "menus");
        for (auto directory = g_get_system_config_dirs(); *directory; ++directory) {
            directories.push_back(std::filesystem::path{*directory} / "menus");
        }
        return directories;
    }

    void ToolCatalog::loadPlatformEntries() {
        const MenuResources resources;
        if (auto menu = loadXdgMenu()) {
            entries = std::move(*menu);
            for (auto &entry : entries) {
                if (!entry.icon.empty()) {
                    const std::unique_ptr<GIcon, decltype(&g_object_unref)> icon{
                        g_icon_new_for_string(entry.icon.c_str(), nullptr),
                        g_object_unref};
                    entry.icon = resources.icons.resolve(icon.get());
                }
            }
            const auto directory = getUserLauncherDirectory();
            std::vector<DesktopEntry> personal;
            std::error_code error;
            for (std::filesystem::directory_iterator item{directory, error}, end; !error && item != end;
                 item.increment(error)) {
                if (item->path().extension() != ".desktop") {
                    continue;
                }
                const auto id = item->path().filename().string();
                if (std::ranges::any_of(entries, [&id](const auto &entry) {
                        return entry.kind == DesktopEntryKind::TOOL && entry.id == id;
                    })) {
                    continue;
                }
                const std::unique_ptr<GDesktopAppInfo, decltype(&g_object_unref)> app{
                    g_desktop_app_info_new_from_filename(item->path().c_str()),
                    g_object_unref};
                if (app && g_desktop_app_info_get_boolean(app.get(), "X-Etabli-Launcher") &&
                    g_app_info_should_show(G_APP_INFO(app.get()))) {
                    resources.appendApplication(personal, app.get(), id.c_str(), "/etabli/personal");
                }
            }
            if (!personal.empty()) {
                entries.push_back({DesktopEntryKind::CATEGORY, "/etabli/personal", "etabli_launcher_personal"});
                entries.append_range(std::move(personal));
            }
            return;
        }

        constexpr std::array categories{
            "AudioVideo",
            "Audio",
            "Video",
            "Development",
            "Education",
            "HealthFitness",
            "Game",
            "Graphics",
            "Network",
            "Office",
            "Science",
            "Settings",
            "System",
            "Utility"};
        std::map<std::string, std::vector<DesktopEntry>> groups;
        const auto freeApplications = [](GList *list) { g_list_free_full(list, g_object_unref); };
        const std::unique_ptr<GList, decltype(freeApplications)> applications{g_app_info_get_all(), freeApplications};
        for (auto *item = applications.get(); item; item = item->next) {
            auto *info = G_APP_INFO(item->data);
            if (!G_IS_DESKTOP_APP_INFO(info) || !g_app_info_should_show(info)) {
                continue;
            }
            auto *app = G_DESKTOP_APP_INFO(info);
            const auto *id = g_app_info_get_id(info);
            const auto *declared = g_desktop_app_info_get_categories(app);
            const std::unique_ptr<char *, decltype(&g_strfreev)> values{
                declared ? g_strsplit(declared, ";", -1) : nullptr,
                g_strfreev};
            bool grouped{};
            for (const auto *name : categories) {
                if (values && g_strv_contains(values.get(), name)) {
                    resources.appendApplication(groups[name], app, id, std::string{"/fallback/"} + name);
                    grouped = true;
                }
            }
            if (!grouped) {
                resources.appendApplication(groups["Other"], app, id, "/fallback/Other");
            }
        }
        for (auto &[name, apps] : groups) {
            if (!apps.empty()) {
                std::ranges::sort(apps, {}, &DesktopEntry::label);
                entries.push_back({DesktopEntryKind::CATEGORY, "/fallback/" + name, "etabli_xdg_" + name});
                entries.append_range(std::move(apps));
            }
        }
    }

    std::uint32_t ToolCatalog::launch(const DesktopEntry &entry) const {
        const std::unique_ptr<GDesktopAppInfo, decltype(&g_object_unref)> app{
            g_desktop_app_info_new_from_filename(entry.target.c_str()),
            g_object_unref};
        if (!app) {
            throw std::runtime_error{entry.target.string()};
        }
        std::uint32_t processId{};
        const std::unique_ptr<GAppLaunchContext, decltype(&g_object_unref)> context{
            g_app_launch_context_new(),
            g_object_unref};
        g_signal_connect(
            context.get(),
            "launched",
            G_CALLBACK(+[](GAppLaunchContext *, GAppInfo *, GVariant *data, gpointer userData) {
                gint pid{};
                if (g_variant_lookup(data, "pid", "i", &pid) && pid > 0) {
                    *static_cast<std::uint32_t *>(userData) = static_cast<std::uint32_t>(pid);
                }
            }),
            &processId);
        GError *error{};
        if (!g_app_info_launch(G_APP_INFO(app.get()), nullptr, context.get(), &error)) {
            const std::unique_ptr<GError, decltype(&g_error_free)> failure{error, g_error_free};
            throw std::runtime_error{failure ? failure->message : entry.target.string()};
        }
        return processId;
    }

    std::vector<std::string> ToolCatalog::getWindowApplicationIds(const DesktopEntry &entry) const {
        std::vector<std::string> ids{entry.target.stem().string()};
        const std::unique_ptr<GDesktopAppInfo, decltype(&g_object_unref)> app{
            g_desktop_app_info_new_from_filename(entry.target.c_str()),
            g_object_unref};
        if (app) {
            if (const auto *windowClass = g_desktop_app_info_get_startup_wm_class(app.get());
                windowClass && *windowClass) {
                ids.emplace_back(windowClass);
            }
        }
        return ids;
    }
}
