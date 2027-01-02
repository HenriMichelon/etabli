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

module etabli.edit.sources.git_line_diff;

namespace etabli::edit {
    namespace {
        struct HunkRange {
            std::size_t start;
            std::size_t count;
        };

        std::optional<HunkRange> parseRange(const std::string_view value,
                                            const char prefix) {
            if (!value.starts_with(prefix)) {
                return std::nullopt;
            }
            const auto comma = value.find(',');
            const auto first = value.data() + 1;
            const auto last = value.data() + value.size();
            const auto startEnd = comma == std::string_view::npos ? last : value.data() + comma;
            HunkRange range{0, 1};
            const auto start = std::from_chars(first, startEnd, range.start);
            if (start.ec != std::errc{} || start.ptr != startEnd) {
                return std::nullopt;
            }
            if (comma != std::string_view::npos) {
                const auto count = std::from_chars(startEnd + 1, last, range.count);
                if (count.ec != std::errc{} || count.ptr != last) {
                    return std::nullopt;
                }
            }
            if (range.start == 0 && range.count != 0) {
                return std::nullopt;
            }
            return range;
        }
    }

    std::vector<GitLineChange> gitLineChanges(const std::string_view diff,
                                              const std::size_t lineCount) {
        auto result = std::vector<GitLineChange>(lineCount);
        if (result.empty()) {
            return result;
        }

        auto stream = std::istringstream{std::string{diff}};
        for (std::string line; std::getline(stream, line);) {
            if (!line.starts_with("@@ ")) {
                continue;
            }
            std::istringstream hunk{line};
            std::string opening, oldRange, newRange, closing;
            hunk >> opening >> oldRange >> newRange >> closing;
            const auto removed = parseRange(oldRange, '-');
            const auto added = parseRange(newRange, '+');
            if (closing != "@@" || !removed || !added) {
                continue;
            }
            const auto first = added->count == 0 ? added->start : added->start - 1;
            const auto visible = std::min(added->count, lineCount - std::min(first, lineCount));
            if (removed->count > added->count) {
                const auto following = std::min(first, lineCount - 1);
                result[following + std::min(visible, lineCount - 1 - following)] = GitLineChange::DELETED;
            }
            for (auto index = std::size_t{0}; index < visible; ++index) {
                auto &marker = result[first + index];
                if (marker != GitLineChange::DELETED) {
                    marker = index < removed->count ? GitLineChange::MODIFIED : GitLineChange::ADDED;
                }
            }
        }
        return result;
    }
}
