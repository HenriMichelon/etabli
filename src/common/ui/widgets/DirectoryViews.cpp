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

module etabli.ui.directory_views;

import std;
import etabli.log;
import etabli.types;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.grid;
import etabli.ui.icon_grid;
import etabli.ui.scroll_bar;
import etabli.ui.table;
import etabli.window_event;
import etabli.window_state_database;

namespace etabli::ui {
    bool DirectoryViews::navigateSelection(
        const Key &key,
        bool listView,
        IconGrid &icons,
        Table &list) {
        if ((key.code != KeyCode::down && key.code != KeyCode::tab) || key.modifiers.ctrl || key.modifiers.alt ||
            key.modifiers.super) {
            return false;
        }
        const auto count = listView ? list.getModelRowCount() : icons.getItemCount();
        if (count == 0) {
            return true;
        }

        auto &view = listView ? static_cast<Widget &>(list) : icons;
        view.setFocus();
        if (key.code == KeyCode::down) {
            return view.eventKeyDown(key.code);
        }

        const auto selected = listView ? list.getSelectedRow() : icons.getSelectedIndex();
        const auto next = key.modifiers.shift ? (selected <= 0 ? count - 1 : selected - 1) : (selected + 1) % count;
        if (listView) {
            list.setSelectedRow(next);
        } else {
            icons.setSelectedIndex(next);
        }
        return true;
    }

    std::optional<DirectorySort> DirectoryViews::loadSort(const std::filesystem::path &directory) {
        if (const auto sort = loadDirectorySort(directory)) {
            return DirectorySort{.column = sort->first, .descending = sort->second};
        }
        return std::nullopt;
    }

    void DirectoryViews::saveSort(
        const std::filesystem::path &directory,
        DirectorySort sort) {
        if (!saveDirectorySort(directory, sort.column, sort.descending)) {
            Log::warning("Could not save directory sort preferences for ", directory);
        }
    }

    void DirectoryViews::create(
        Widget &content,
        const DirectoryViewsStyle &style,
        const std::shared_ptr<VScrollBar> &scroll,
        bool multiple,
        bool listView) {
        icons = content.create<IconGrid>(Alignment::FILL, style.icons, scroll);
        list = content.create<Table>(Alignment::FILL, style.selectionResource, scroll);
        icons->setMultiSelectionEnabled(multiple);
        list->setMultiSelectionEnabled(multiple);
        list->setFont(style.listFont);
        list->getGrid()->setDrawBackground(false);
        list->addColumn(style.nameColumn);
        setListView(listView);
    }

    void DirectoryViews::setZoom(
        const DirectoryViewsStyle &style,
        float zoom) const {
        icons->setZoom(zoom);
        list->setFontScale(style.fontScale * zoom);
        list->setDefaultRowHeight(style.rowHeight * zoom);
    }

    void DirectoryViews::setListView(bool listView) const {
        list->setVisible(listView);
        icons->setVisible(!listView);
    }

    void DirectoryViews::sortEntries(
        std::vector<DirectoryEntry> &entries,
        int32 column,
        bool descending) {
        const auto less = [descending](const auto &left, const auto &right) {
            return descending ? right < left : left < right;
        };
        std::ranges::sort(entries, [&](const DirectoryEntry &left, const DirectoryEntry &right) {
            if (left.label.empty() != right.label.empty()) {
                return !left.label.empty();
            }
            if (left.folder != right.folder) {
                return left.folder;
            }
            if (column == 1) {
                if (left.typeLabel != right.typeLabel) {
                    return less(left.typeLabel, right.typeLabel);
                }
                if (!left.typeLabel && left.path.extension() != right.path.extension()) {
                    return less(left.path.extension(), right.path.extension());
                }
            }
            if (column == 2 && left.size != right.size) {
                return less(left.size, right.size);
            }
            if (column == 3 && left.modified != right.modified) {
                return less(left.modified, right.modified);
            }
            return less(left.path, right.path);
        });
    }

    void DirectoryViews::addColumns(
        Table &table,
        const DirectoryColumnStyle &style) {
        table.addColumn(style.typeColumn, style.typeWidth);
        table.addColumn(style.sizeColumn, style.sizeWidth);
        table.addColumn(style.dateColumn, style.dateWidth);
    }

    std::string DirectoryViews::formatFileSize(
        std::uintmax_t bytes,
        const DirectoryColumnStyle &style) {
        const auto &units = style.sizeUnits;
        constexpr double unitSize = 1024.0;
        if (bytes < 1024) {
            return std::format("{} {}", bytes, units.front());
        }

        auto size = static_cast<double>(bytes);
        std::size_t unit = 0;
        while (size >= unitSize && unit + 1 < units.size()) {
            size /= unitSize;
            ++unit;
        }

        auto tenths = static_cast<std::uintmax_t>(std::round(size * 10));
        if (tenths == 10240 && unit + 1 < units.size()) {
            tenths = 10;
            ++unit;
        }
        if (tenths % 10 == 0) {
            return std::format("{} {}", tenths / 10, units[unit]);
        }
        return std::format("{}{}{} {}", tenths / 10, style.decimalSeparator, tenths % 10, units[unit]);
    }

    std::shared_ptr<Widget> DirectoryViews::createDetailCell(
        int32 column,
        std::string type,
        std::optional<std::uintmax_t> size,
        std::optional<std::filesystem::file_time_type> modified,
        const DirectoryColumnStyle &style) {
        if (column == 1) {
            return std::make_shared<Text>(std::move(type));
        }
        if (column == 2 && size) {
            auto cell = std::make_shared<Panel>();
            cell->setDrawBackground(false);
            cell->create<Text>(Alignment::RIGHTCENTER, formatFileSize(*size, style));
            return cell;
        }
        if (column == 3 && modified) {
            const auto elapsed = *modified - std::chrono::file_clock::now();
            const auto date = std::chrono::floor<std::chrono::minutes>(
                std::chrono::system_clock::now() +
                std::chrono::duration_cast<std::chrono::system_clock::duration>(elapsed));
            return std::make_shared<Text>(std::format("{:%F %R}", date));
        }
        return {};
    }
}
