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

module etabli.edit.sources.diff_editor;

import std;
import etabli.context;
import etabli.edit.events;
import etabli.edit.sources.editor_font;
import etabli.edit.sources.lsp_types;
import etabli.edit.ui.theme;
import etabli.event_manager;
import etabli.locale;
import etabli.native_window;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.text;
import etabli.ui.tree_view;

namespace etabli::edit {
    namespace {
        std::vector<std::string_view> comparisonLines(std::string_view text) {
            constexpr std::string_view bom{"\xef\xbb\xbf"};
            if (text.starts_with(bom)) {
                text.remove_prefix(bom.size());
            }
            std::vector<std::string_view> result;
            while (!text.empty()) {
                const auto newline = text.find('\n');
                if (newline == std::string_view::npos) {
                    result.push_back(text);
                    break;
                }
                const auto length = newline > 0 && text[newline - 1] == '\r' ? newline - 1 : newline;
                result.push_back(text.substr(0, length));
                text.remove_prefix(newline + 1);
            }
            return result;
        }
    }

    void DiffEditor::compareDisk(
        const std::string_view disk,
        const std::string_view buffer) {
        const auto diskLines = comparisonLines(disk);
        const auto bufferLines = comparisonLines(buffer);
        const auto common = std::min(diskLines.size(), bufferLines.size());
        std::size_t prefix = 0;
        while (prefix < common && diskLines[prefix] == bufferLines[prefix]) {
            ++prefix;
        }
        std::size_t suffix = 0;
        while (prefix + suffix < common &&
               diskLines[diskLines.size() - suffix - 1] == bufferLines[bufferLines.size() - suffix - 1]) {
            ++suffix;
        }
        if (prefix == diskLines.size() && prefix == bufferLines.size() &&
            disk.ends_with('\n') == buffer.ends_with('\n')) {
            setDiff(_T("source_disk_same_text"));
            return;
        }

        const auto start = prefix > 3 ? prefix - 3 : 0;
        const auto trailing = std::min(suffix, std::size_t{3});
        std::string diff = "--- " + _T("source_disk_version") + "\n+++ " + _T("source_buffer_version") + "\n";
        diff += std::format("@@ -{} +{} @@\n", start + 1, start + 1);
        for (auto index = start; index < prefix; ++index) {
            diff += std::format(" {}\n", bufferLines[index]);
        }
        for (auto index = prefix; index < diskLines.size() - suffix; ++index) {
            diff += std::format("-{}\n", diskLines[index]);
        }
        for (auto index = prefix; index < bufferLines.size() - suffix; ++index) {
            diff += std::format("+{}\n", bufferLines[index]);
        }
        for (auto index = bufferLines.size() - suffix; index < bufferLines.size() - suffix + trailing; ++index) {
            diff += std::format(" {}\n", bufferLines[index]);
        }
        if (disk.ends_with('\n') != buffer.ends_with('\n')) {
            diff += _T(disk.ends_with('\n') ? "source_buffer_no_final_newline" : "source_disk_no_final_newline");
        }
        setDiff(diff);
    }

    DiffEditor::DiffEditor(
        const std::filesystem::path &file,
        const Theme &theme)
        : Widget{WIDGET},
          theme{theme} {
        allowFocus = true;
        lines = create<ui::TreeView>(ui::Alignment::FILL);
        lines->setFont(loadEditorFont());
        lines->setFontScale(getSourceEditorFontScale());
        subscribe(ui::UIEvent::OnDoubleClickItem, lines->id, [this, file](const auto &event) {
            if (!event.payload.item) {
                return;
            }
            const auto target = std::any_cast<std::size_t>(&event.payload.item->getUserData());
            std::error_code error;
            if (target && *target && std::filesystem::is_regular_file(file, error)) {
                ctx().events.pushFrom(getNativeWindow().id, NAVIGATE_SOURCE, SymbolLocation{file, *target - 1});
            }
        });
    }

    void DiffEditor::setDiff(const std::string &diff) {
        lines->updateItems([&] {
            lines->removeAllItems();
            std::istringstream input{diff.empty() ? _T("git_empty_diff") : diff};
            std::size_t sourceLine = 0;
            for (std::string line; std::getline(input, line);) {
                std::size_t target = 0;
                if (line.starts_with("@@ ")) {
                    sourceLine = 0;
                    const auto range = line.find(" +");
                    if (range != std::string::npos) {
                        const auto end = line.data() + line.size();
                        const auto [next, error] = std::from_chars(line.data() + range + 2, end, sourceLine);
                        if (error == std::errc{}) {
                            if (std::string_view(next, end).starts_with(",0 ")) {
                                ++sourceLine;
                            }
                            target = sourceLine;
                        }
                    }
                } else if (line.starts_with("diff ")) {
                    sourceLine = 0;
                } else if (sourceLine && !line.empty()) {
                    if (line.front() == ' ' || line.front() == '+') {
                        target = sourceLine++;
                    } else if (line.front() == '-') {
                        target = sourceLine;
                    }
                }
                const auto label = std::make_shared<ui::Text>(line.empty() ? " " : line);
                if (line.starts_with("@@ ")) {
                    label->setTextColor(theme.GIT_PANEL_COLORS.modified);
                } else if (line.starts_with("+")) {
                    label->setTextColor(theme.GIT_PANEL_COLORS.added);
                } else if (line.starts_with("-")) {
                    label->setTextColor(theme.GIT_PANEL_COLORS.deleted);
                }
                lines->addItem(label)->setUserData(target);
            }
        });
    }
}
