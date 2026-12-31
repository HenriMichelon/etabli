module;
#include <gio/gdesktopappinfo.h>
#include <gtk/gtk.h>

module etabli.app.applications.tool_catalog;

import std;
import etabli.app.applications.xdg_menu;

namespace etabli {
    namespace {
        struct MenuResources {
            const std::unique_ptr<GtkIconTheme, decltype(&g_object_unref)> icons{gtk_icon_theme_new(), g_object_unref};

            std::string getIcon(GIcon *icon) const {
                if (!icon) {
                    return {};
                }
                std::unique_ptr<GtkIconInfo, decltype(&g_object_unref)> info{
                    gtk_icon_theme_lookup_by_gicon(icons.get(), icon, 48, GTK_ICON_LOOKUP_USE_BUILTIN),
                    g_object_unref};
                const auto *filename = info ? gtk_icon_info_get_filename(info.get()) : nullptr;
                if (filename) {
                    const std::string path{filename};
                    if (path.ends_with(".png") || path.ends_with(".svg")) {
                        return path;
                    }
                }
                return {};
            }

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
                entries.push_back(
                    {DesktopEntryKind::TOOL,
                     id,
                     g_app_info_get_display_name(info),
                     getIcon(g_app_info_get_icon(info)),
                     filename,
                     parent});
            }
        };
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
                    entry.icon = resources.getIcon(icon.get());
                }
            }
            return;
        }

        constexpr std::array categories{
            "AudioVideo",
            "Audio",
            "Video",
            "Development",
            "Education",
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

    void ToolCatalog::launch(const DesktopEntry &entry) const {
        const std::unique_ptr<GDesktopAppInfo, decltype(&g_object_unref)> app{
            g_desktop_app_info_new_from_filename(entry.target.c_str()),
            g_object_unref};
        if (!app) {
            throw std::runtime_error{entry.target.string()};
        }
        GError *error{};
        if (!g_app_info_launch(G_APP_INFO(app.get()), nullptr, nullptr, &error)) {
            const std::unique_ptr<GError, decltype(&g_error_free)> failure{error, g_error_free};
            throw std::runtime_error{failure ? failure->message : entry.target.string()};
        }
    }
}
