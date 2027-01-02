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

export module etabli.ui.directory_views;

import std;
import etabli.types;
import etabli.resources.font;
import etabli.ui.core;
import etabli.ui.icon_grid;
import etabli.ui.scroll_bar;
import etabli.ui.table;
import etabli.window_event;

export namespace etabli::ui {
    struct DirectoryViewsStyle {
        IconGridStyle icons;
        std::string selectionResource;
        std::shared_ptr<Font> listFont;
        float fontScale{};
        float rowHeight{};
        std::string nameColumn;
    };

    struct DirectoryColumnStyle {
        std::string typeColumn;
        std::string sizeColumn;
        std::string dateColumn;
        float typeWidth{};
        float sizeWidth{};
        float dateWidth{};
        std::string folderLabel;
        std::string fileLabel;
        std::array<std::string, 7> sizeUnits;
        std::string decimalSeparator;
    };

    struct DirectoryEntry {
        std::filesystem::path path;
        bool folder{};
        std::u8string label;
        std::optional<std::uintmax_t> size;
        std::optional<std::filesystem::file_time_type> modified;
        std::optional<std::string> typeLabel;
    };

    struct DirectorySort {
        int32 column{};
        bool descending{};

        bool operator==(const DirectorySort &) const = default;
    };

    class DirectoryViews {
    public:
        std::shared_ptr<IconGrid> icons;
        std::shared_ptr<Table> list;

        void create(
            Widget &content,
            const DirectoryViewsStyle &style,
            const std::shared_ptr<VScrollBar> &scroll,
            bool multiple,
            bool listView);
        void setZoom(
            const DirectoryViewsStyle &style,
            float zoom) const;
        void setListView(bool listView) const;
        static bool navigateSelection(
            const Key &key,
            bool listView,
            IconGrid &icons,
            Table &list);
        static std::optional<DirectorySort> loadSort(const std::filesystem::path &directory);
        static void saveSort(
            const std::filesystem::path &directory,
            DirectorySort sort);
        static void sortEntries(
            std::vector<DirectoryEntry> &entries,
            int32 column,
            bool descending);
        static void addColumns(
            Table &table,
            const DirectoryColumnStyle &style);
        static std::string formatFileSize(
            std::uintmax_t bytes,
            const DirectoryColumnStyle &style);
        static std::shared_ptr<Widget> createDetailCell(
            int32 column,
            std::string type,
            std::optional<std::uintmax_t> size,
            std::optional<std::filesystem::file_time_type> modified,
            const DirectoryColumnStyle &style);
    };
}
