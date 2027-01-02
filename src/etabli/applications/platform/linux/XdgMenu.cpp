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
#include <glib.h>

module etabli.app.applications.xdg_menu;

import std;
import etabli.app.applications.tool_catalog;

namespace etabli {
    namespace {
        using Path = std::filesystem::path;

        struct XmlNode {
            std::string tag;
            std::string text;
            std::map<std::string, std::string> attributes;
            std::vector<XmlNode> children;

            std::string_view attribute(const std::string &name) const {
                const auto found = attributes.find(name);
                return found == attributes.end() ? std::string_view{} : found->second;
            }

            std::string value(std::string_view name) const {
                for (auto item = children.rbegin(); item != children.rend(); ++item) {
                    if (item->tag == name) {
                        return item->text;
                    }
                }
                return {};
            }
        };

        std::optional<XmlNode> parseMenu(const Path &path) {
            std::ifstream input{path};
            if (!input) {
                return {};
            }
            const std::string contents{std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
            XmlNode document;
            std::vector stack{&document};
            const GMarkupParser parser{
                .start_element =
                    [](GMarkupParseContext *,
                       const gchar *name,
                       const gchar **keys,
                       const gchar **values,
                       gpointer data,
                       GError **) {
                        auto &nodes = *static_cast<std::vector<XmlNode *> *>(data);
                        auto &node = nodes.back()->children.emplace_back(name);
                        for (; *keys; ++keys, ++values) {
                            node.attributes.emplace(*keys, *values);
                        }
                        nodes.push_back(&node);
                    },
                .end_element =
                    [](GMarkupParseContext *, const gchar *, gpointer data, GError **) {
                        auto &nodes = *static_cast<std::vector<XmlNode *> *>(data);
                        auto &text = nodes.back()->text;
                        const auto first = text.find_first_not_of(" \t\r\n");
                        text = first == std::string::npos
                                   ? std::string{}
                                   : text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
                        nodes.pop_back();
                    },
                .text =
                    [](GMarkupParseContext *, const gchar *text, gsize length, gpointer data, GError **) {
                        static_cast<std::vector<XmlNode *> *>(data)->back()->text.append(text, length);
                    }};
            const std::unique_ptr<GMarkupParseContext, decltype(&g_markup_parse_context_free)> context{
                g_markup_parse_context_new(&parser, G_MARKUP_TREAT_CDATA_AS_TEXT, &stack, nullptr),
                g_markup_parse_context_free};
            if (!g_markup_parse_context_parse(context.get(), contents.data(), contents.size(), nullptr) ||
                !g_markup_parse_context_end_parse(context.get(), nullptr) || document.children.size() != 1 ||
                document.children.front().tag != "Menu") {
                return {};
            }
            return std::move(document.children.front());
        }

        std::vector<Path> xdgPaths(
            const char *user,
            const char *const *system) {
            std::vector<Path> paths{user};
            for (; *system; ++system) {
                paths.emplace_back(*system);
            }
            return paths;
        }

        bool isFile(const Path &path) {
            std::error_code error;
            return std::filesystem::is_regular_file(path, error);
        }

        class MenuFiles {
        public:
            const std::vector<Path> config{xdgPaths(g_get_user_config_dir(), g_get_system_config_dirs())};
            const std::vector<Path> data{xdgPaths(g_get_user_data_dir(), g_get_system_data_dirs())};

            std::optional<XmlNode> load(
                const Path &path,
                const Path &configName) {
                std::error_code error;
                auto canonical = std::filesystem::weakly_canonical(path, error);
                if (error || !active.insert(canonical).second) {
                    return {};
                }
                auto menu = parseMenu(path);
                if (menu) {
                    expand(*menu, path, configName);
                }
                active.erase(canonical);
                return menu;
            }

        private:
            std::set<Path> active;

            void mergeFile(
                std::vector<XmlNode> &children,
                const Path &path,
                const Path &configName) {
                if (auto menu = load(path, configName)) {
                    for (auto &child : menu->children) {
                        if (child.tag != "Name") {
                            children.push_back(std::move(child));
                        }
                    }
                }
            }

            void mergeDirectory(
                std::vector<XmlNode> &children,
                const Path &path) {
                std::error_code error;
                std::vector<Path> files;
                std::filesystem::directory_iterator item{
                    path,
                    std::filesystem::directory_options::skip_permission_denied,
                    error};
                for (; !error && item != std::filesystem::directory_iterator{}; item.increment(error)) {
                    if (item->path().extension() == ".menu" && isFile(item->path())) {
                        files.push_back(item->path());
                    }
                }
                std::ranges::sort(files);
                for (const auto &file : files) {
                    mergeFile(children, file, {});
                }
            }

            void expand(
                XmlNode &menu,
                const Path &source,
                const Path &configName) {
                std::vector<XmlNode> expanded;
                for (auto &child : menu.children) {
                    if (child.tag == "MergeFile") {
                        if (child.attribute("type") == "parent") {
                            bool parent{};
                            if (!configName.empty()) {
                                for (const auto &directory : config) {
                                    const auto candidate = directory / configName;
                                    if (parent && isFile(candidate)) {
                                        mergeFile(expanded, candidate, configName);
                                        break;
                                    }
                                    parent |= candidate.lexically_normal() == source.lexically_normal();
                                }
                            }
                        } else if (!child.text.empty()) {
                            mergeFile(expanded, source.parent_path() / child.text, {});
                        }
                    } else if (child.tag == "MergeDir") {
                        if (!child.text.empty()) {
                            mergeDirectory(expanded, source.parent_path() / child.text);
                        }
                    } else if (child.tag == "DefaultMergeDirs") {
                        const auto name = configName.empty() ? source.stem().string() + "-merged"
                                                             : "applications-merged";
                        for (const auto &directory : config | std::views::reverse) {
                            mergeDirectory(expanded, directory / "menus" / name);
                        }
                    } else if (child.tag == "DefaultAppDirs" || child.tag == "DefaultDirectoryDirs") {
                        const bool application = child.tag == "DefaultAppDirs";
                        for (const auto &directory : data | std::views::reverse) {
                            expanded.push_back(
                                {application ? "AppDir" : "DirectoryDir",
                                 (directory / (application ? "applications" : "desktop-directories")).string()});
                        }
                    } else {
                        if (child.tag == "AppDir" || child.tag == "DirectoryDir") {
                            child.text = (source.parent_path() / child.text).lexically_normal().string();
                        } else if (child.tag == "Menu") {
                            expand(child, source, configName);
                        }
                        expanded.push_back(std::move(child));
                    }
                }
                menu.children = std::move(expanded);
            }
        };

        void mergeSubmenus(XmlNode &menu) {
            std::vector<XmlNode> normalized;
            for (auto &child : menu.children) {
                if (child.tag == "Menu") {
                    const auto name = child.value("Name");
                    if (name.empty()) {
                        continue;
                    }
                    const auto earlier = std::ranges::find_if(normalized, [&name](const auto &item) {
                        return item.tag == "Menu" && item.value("Name") == name;
                    });
                    if (earlier != normalized.end()) {
                        child.children.insert_range(child.children.begin(), std::move(earlier->children));
                        normalized.erase(earlier);
                    }
                }
                normalized.push_back(std::move(child));
            }
            menu.children = std::move(normalized);
        }

        auto findSubmenu(
            XmlNode &menu,
            std::string_view name) {
            return std::ranges::find_if(menu.children, [name](const auto &item) {
                return item.tag == "Menu" && item.value("Name") == name;
            });
        }

        std::optional<XmlNode> takeSubmenu(
            XmlNode &menu,
            std::string_view path) {
            const auto slash = path.find('/');
            const auto found = findSubmenu(menu, path.substr(0, slash));
            if (found == menu.children.end()) {
                return {};
            }
            if (slash != path.npos) {
                return takeSubmenu(*found, path.substr(slash + 1));
            }
            auto result = std::move(*found);
            menu.children.erase(found);
            std::erase_if(result.children, [](const auto &item) { return item.tag == "Name"; });
            return result;
        }

        void insertSubmenu(
            XmlNode &menu,
            std::string_view path,
            XmlNode content) {
            const auto slash = path.find('/');
            const auto name = path.substr(0, slash);
            auto found = findSubmenu(menu, name);
            if (found == menu.children.end()) {
                menu.children.push_back({.tag = "Menu", .children = {{"Name", std::string{name}}}});
                found = std::prev(menu.children.end());
            }
            if (slash == path.npos) {
                found->children.append_range(std::move(content.children));
                mergeSubmenus(*found);
            } else {
                insertSubmenu(*found, path.substr(slash + 1), std::move(content));
            }
        }

        void normalize(XmlNode &menu) {
            mergeSubmenus(menu);
            for (auto &child : menu.children) {
                if (child.tag == "Menu") {
                    normalize(child);
                }
            }
            std::vector<std::pair<std::string, std::string>> moves;
            for (const auto &child : menu.children) {
                if (child.tag == "Move") {
                    moves.emplace_back(child.value("Old"), child.value("New"));
                }
            }
            for (const auto &[source, target] : moves) {
                if (!source.empty() && !target.empty() && source != target && !target.starts_with(source + "/")) {
                    if (auto content = takeSubmenu(menu, source)) {
                        insertSubmenu(menu, target, std::move(*content));
                    }
                }
            }
        }

        struct Application {
            DesktopEntry entry;
            std::vector<std::string> categories;
            bool visible{};
        };

        using Applications = std::map<std::string, Application>;

        Applications readApplications(const Path &directory) {
            Applications applications;
            std::error_code error;
            std::filesystem::recursive_directory_iterator item{
                directory,
                std::filesystem::directory_options::skip_permission_denied,
                error};
            for (; !error && item != std::filesystem::recursive_directory_iterator{}; item.increment(error)) {
                if (item->path().extension() != ".desktop" || !isFile(item->path())) {
                    continue;
                }
                auto id = item->path().lexically_relative(directory).generic_string();
                std::ranges::replace(id, '/', '-');
                const std::unique_ptr<GDesktopAppInfo, decltype(&g_object_unref)> app{
                    g_desktop_app_info_new_from_filename(item->path().c_str()),
                    g_object_unref};
                if (!app) {
                    const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> file{
                        g_key_file_new(),
                        g_key_file_unref};
                    if (g_key_file_load_from_file(file.get(), item->path().c_str(), G_KEY_FILE_NONE, nullptr) &&
                        g_key_file_get_boolean(file.get(), "Desktop Entry", "Hidden", nullptr)) {
                        applications.insert_or_assign(id, Application{});
                    }
                    continue;
                }
                auto *info = G_APP_INFO(app.get());
                auto *icon = g_app_info_get_icon(info);
                const std::unique_ptr<char, decltype(&g_free)> iconName{
                    icon ? g_icon_to_string(icon) : nullptr,
                    g_free};
                Application application{
                    {DesktopEntryKind::TOOL,
                     id,
                     g_app_info_get_display_name(info),
                     iconName ? iconName.get() : "",
                     item->path(),
                     {}},
                    {},
                    !g_desktop_app_info_get_is_hidden(app.get()) && g_app_info_should_show(info)};
                if (const auto *categories = g_desktop_app_info_get_categories(app.get())) {
                    const std::unique_ptr<char *, decltype(&g_strfreev)> values{
                        g_strsplit(categories, ";", -1),
                        g_strfreev};
                    for (auto **value = values.get(); *value; ++value) {
                        application.categories.emplace_back(*value);
                    }
                }
                applications.insert_or_assign(id, std::move(application));
            }
            return applications;
        }

        bool matches(
            const XmlNode &rule,
            const Application &app) {
            if (rule.tag == "All") {
                return true;
            }
            if (rule.tag == "Filename") {
                return rule.text == app.entry.id;
            }
            if (rule.tag == "Category") {
                return std::ranges::contains(app.categories, rule.text);
            }
            const auto match = [&app](const XmlNode &child) { return matches(child, app); };
            if (rule.tag == "And") {
                return !rule.children.empty() && std::ranges::all_of(rule.children, match);
            }
            if (rule.tag == "Not") {
                return std::ranges::none_of(rule.children, match);
            }
            return (rule.tag == "Or" || rule.tag == "Include" || rule.tag == "Exclude") &&
                   std::ranges::any_of(rule.children, match);
        }

        bool isVisible(GKeyFile *file) {
            if (g_key_file_get_boolean(file, "Desktop Entry", "Hidden", nullptr) ||
                g_key_file_get_boolean(file, "Desktop Entry", "NoDisplay", nullptr)) {
                return false;
            }
            const std::unique_ptr<char *, decltype(&g_strfreev)> only{
                g_key_file_get_string_list(file, "Desktop Entry", "OnlyShowIn", nullptr, nullptr),
                g_strfreev};
            const std::unique_ptr<char *, decltype(&g_strfreev)> excluded{
                g_key_file_get_string_list(file, "Desktop Entry", "NotShowIn", nullptr, nullptr),
                g_strfreev};
            const auto *current = g_getenv("XDG_CURRENT_DESKTOP");
            const std::unique_ptr<char *, decltype(&g_strfreev)> desktops{
                g_strsplit(current ? current : "", ":", -1),
                g_strfreev};
            for (auto **desktop = desktops.get(); *desktop; ++desktop) {
                if (only && g_strv_contains(only.get(), *desktop)) {
                    return true;
                }
                if (excluded && g_strv_contains(excluded.get(), *desktop)) {
                    return false;
                }
            }
            return !only;
        }

        struct Menu {
            DesktopEntry entry;
            std::string name;
            const XmlNode *layout{};
            const XmlNode *defaultLayout{};
            std::vector<Menu> children;
            std::vector<const Application *> candidates;
            std::vector<DesktopEntry> applications;
            bool onlyUnallocated{};
        };

        bool readDirectory(
            DesktopEntry &entry,
            const XmlNode &definition,
            const std::vector<Path> &directories) {
            for (const auto &node : definition.children | std::views::reverse) {
                if (node.tag != "Directory" || node.text.empty()) {
                    continue;
                }
                for (const auto &directory : directories | std::views::reverse) {
                    const auto path = directory / node.text;
                    const std::unique_ptr<GKeyFile, decltype(&g_key_file_unref)> file{
                        g_key_file_new(),
                        g_key_file_unref};
                    if (!g_key_file_load_from_file(file.get(), path.c_str(), G_KEY_FILE_NONE, nullptr)) {
                        continue;
                    }
                    const std::unique_ptr<char, decltype(&g_free)> label{
                        g_key_file_get_locale_string(file.get(), "Desktop Entry", "Name", nullptr, nullptr),
                        g_free};
                    const std::unique_ptr<char, decltype(&g_free)> icon{
                        g_key_file_get_string(file.get(), "Desktop Entry", "Icon", nullptr),
                        g_free};
                    if (label) {
                        entry.label = label.get();
                    }
                    if (icon) {
                        entry.icon = icon.get();
                    }
                    return isVisible(file.get());
                }
            }
            return true;
        }

        std::optional<Menu> resolveMenu(
            const XmlNode &definition,
            std::map<
                Path,
                Applications> &cache,
            std::map<
                std::string,
                const Application *> apps,
            std::vector<Path> directories,
            const XmlNode *defaultLayout,
            const std::string &parent,
            bool root = false) {
            Menu menu;
            menu.name = definition.value("Name");
            menu.entry = {
                DesktopEntryKind::CATEGORY,
                root ? std::string{} : std::format("{}/{}:{}", parent, menu.name.size(), menu.name),
                menu.name,
                {},
                {},
                parent};
            menu.defaultLayout = defaultLayout;
            bool deleted{};
            std::vector<const XmlNode *> rules;
            for (const auto &node : definition.children) {
                if (node.tag == "AppDir") {
                    const Path path{node.text};
                    auto [item, inserted] = cache.try_emplace(path);
                    if (inserted) {
                        item->second = readApplications(path);
                    }
                    for (const auto &[id, app] : item->second) {
                        apps.insert_or_assign(id, &app);
                    }
                } else if (node.tag == "DirectoryDir") {
                    directories.emplace_back(node.text);
                } else if (node.tag == "Deleted" || node.tag == "NotDeleted") {
                    deleted = node.tag == "Deleted";
                } else if (node.tag == "OnlyUnallocated" || node.tag == "NotOnlyUnallocated") {
                    menu.onlyUnallocated = node.tag == "OnlyUnallocated";
                } else if (node.tag == "Layout") {
                    menu.layout = &node;
                } else if (node.tag == "DefaultLayout") {
                    menu.defaultLayout = &node;
                } else if (node.tag == "Include" || node.tag == "Exclude") {
                    rules.push_back(&node);
                }
            }
            if (deleted || !readDirectory(menu.entry, definition, directories)) {
                return {};
            }
            for (const auto &[id, app] : apps) {
                if (!app->visible) {
                    continue;
                }
                for (const auto *rule : rules | std::views::reverse) {
                    if (matches(*rule, *app)) {
                        if (rule->tag == "Include") {
                            menu.candidates.push_back(app);
                        }
                        break;
                    }
                }
            }
            for (const auto &node : definition.children) {
                if (node.tag == "Menu") {
                    if (auto child = resolveMenu(node, cache, apps, directories, menu.defaultLayout, menu.entry.id)) {
                        menu.children.push_back(std::move(*child));
                    }
                }
            }
            return menu;
        }

        void allocate(
            Menu &menu,
            std::set<std::string> &allocated,
            bool onlyUnallocated) {
            if (menu.onlyUnallocated == onlyUnallocated) {
                for (const auto *app : menu.candidates) {
                    if (!onlyUnallocated || !allocated.contains(app->entry.id)) {
                        menu.applications.push_back(app->entry);
                        allocated.insert(app->entry.id);
                    }
                }
            }
            for (auto &child : menu.children) {
                allocate(child, allocated, onlyUnallocated);
            }
        }

        struct MenuItem {
            const Menu *submenu{};
            const DesktopEntry *app{};

            const DesktopEntry &entry() const { return submenu ? submenu->entry : *app; }
        };

        std::vector<DesktopEntry> render(
            const Menu &menu,
            const std::string &parent) {
            std::vector<MenuItem> remaining;
            for (const auto &child : menu.children) {
                remaining.push_back({&child});
            }
            for (const auto &app : menu.applications) {
                remaining.push_back({nullptr, &app});
            }
            std::ranges::sort(remaining, [](const auto &left, const auto &right) {
                const auto &a = left.entry();
                const auto &b = right.entry();
                const auto compare = g_utf8_collate(a.label.c_str(), b.label.c_str());
                return compare == 0 ? a.id < b.id : compare < 0;
            });
            std::vector<DesktopEntry> entries;
            const auto *layout = menu.layout ? menu.layout : menu.defaultLayout;

            const auto emit = [&](const MenuItem &item, const XmlNode *placement) {
                auto entry = item.entry();
                entry.category = parent;
                if (!item.submenu) {
                    entries.push_back(std::move(entry));
                    return;
                }
                const auto option = [&](const char *name) {
                    const auto value = placement ? placement->attribute(name) : std::string_view{};
                    return value.empty() && menu.defaultLayout ? menu.defaultLayout->attribute(name) : value;
                };
                auto children = render(*item.submenu, entry.id);
                if (children.empty() && option("show_empty") != "true") {
                    return;
                }
                const auto directlyInside = std::ranges::count(children, entry.id, &DesktopEntry::category);
                int limit = 4;
                if (const auto raw = option("inline_limit"); !raw.empty()) {
                    std::from_chars(raw.data(), raw.data() + raw.size(), limit);
                }
                if (option("inline") == "true" && directlyInside > 0 && (limit == 0 || directlyInside <= limit)) {
                    for (auto &child : children) {
                        if (child.category == entry.id) {
                            child.category = parent;
                            if (directlyInside == 1 && option("inline_alias") == "true") {
                                child.label = entry.label;
                                child.icon = entry.icon;
                            }
                        }
                    }
                } else {
                    entries.push_back(std::move(entry));
                }
                entries.append_range(std::move(children));
            };

            if (layout && !layout->children.empty()) {
                const auto explicitlyPlaces = [](const XmlNode &placement, const MenuItem &item) {
                    return (placement.tag == "Menuname" && item.submenu && item.submenu->name == placement.text) ||
                           (placement.tag == "Filename" && item.app && item.app->id == placement.text);
                };
                for (const auto &placement : layout->children) {
                    if (placement.tag == "Menuname" || placement.tag == "Filename") {
                        const auto found = std::ranges::find_if(remaining, [&](const auto &item) {
                            return explicitlyPlaces(placement, item);
                        });
                        if (found != remaining.end()) {
                            emit(*found, &placement);
                            remaining.erase(found);
                        }
                    } else if (placement.tag == "Merge") {
                        const auto type = placement.attribute("type");
                        std::erase_if(remaining, [&](const auto &item) {
                            const bool matchesType = type == "all" || (item.submenu && type == "menus") ||
                                                     (item.app && type == "files");
                            if (!matchesType ||
                                std::ranges::any_of(layout->children, [&](const auto &explicitPlacement) {
                                    return explicitlyPlaces(explicitPlacement, item);
                                })) {
                                return false;
                            }
                            emit(item, nullptr);
                            return true;
                        });
                    }
                }
            } else {
                for (const auto &item : remaining) {
                    if (item.submenu) {
                        emit(item, nullptr);
                    }
                }
                for (const auto &item : remaining) {
                    if (item.app) {
                        emit(item, nullptr);
                    }
                }
            }
            return entries;
        }
    }

    std::optional<std::vector<DesktopEntry>> loadXdgMenu() {
        MenuFiles files;
        const auto *prefix = g_getenv("XDG_MENU_PREFIX");
        const auto configName = Path{"menus"} / (std::string{prefix ? prefix : ""} + "applications.menu");
        for (const auto &directory : files.config) {
            if (auto definition = files.load(directory / configName, configName)) {
                normalize(*definition);
                std::map<Path, Applications> cache;
                if (auto menu = resolveMenu(*definition, cache, {}, {}, nullptr, {}, true)) {
                    std::set<std::string> allocated;
                    allocate(*menu, allocated, false);
                    allocate(*menu, allocated, true);
                    return render(*menu, {});
                }
                return std::vector<DesktopEntry>{};
            }
        }
        return {};
    }
}
