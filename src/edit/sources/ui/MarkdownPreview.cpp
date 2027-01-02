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

module etabli.edit.sources.markdown_preview;

import std;
import etabli.context;
import etabli.edit.events;
import etabli.ui.style_resource;
import etabli.edit.sources.actions;
import etabli.edit.sources.editor_font;
import etabli.edit.sources.syntax;
import etabli.edit.ui.theme;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.native_window;
import etabli.resources.font;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.panel;
import etabli.ui.rich_text_area;
import etabli.utils;

namespace etabli::edit {
    namespace {
        using namespace std::string_view_literals;

        constexpr std::string_view whitespace{" \t\r"};

        std::string_view trim(std::string_view text) {
            const auto first = text.find_first_not_of(whitespace);
            if (first == std::string_view::npos) {
                return {};
            }
            return text.substr(first, text.find_last_not_of(whitespace) - first + 1);
        }

        void appendLiteral(
            std::string &output,
            std::string_view text) {
            for (const auto character : text) {
                if (character == '[') {
                    output += "[[b][/b]";
                } else {
                    output += character;
                }
            }
        }

        std::size_t findUnescaped(
            std::string_view text,
            std::string_view marker,
            std::size_t from) {
            auto position = text.find(marker, from);
            while (position != std::string_view::npos) {
                auto escape = position;
                while (escape > from && text[escape - 1] == '\\') {
                    --escape;
                }
                if ((position - escape) % 2 == 0) {
                    return position;
                }
                position = text.find(marker, position + marker.size());
            }
            return position;
        }

        bool appendLink(
            std::string &output,
            std::string_view &text,
            unsigned depth);

        void appendInline(
            std::string &output,
            std::string_view text,
            unsigned depth = 0) {
            if (depth == 8) {
                appendLiteral(output, text);
                return;
            }
            constexpr std::array markers{
                std::pair{"***"sv, "[b][u]"sv},
                std::pair{"___"sv, "[b][u]"sv},
                std::pair{"**"sv, "[b]"sv},
                std::pair{"__"sv, "[b]"sv},
                std::pair{"~~"sv, "[s]"sv},
                std::pair{"*"sv, "[u]"sv},
                std::pair{"_"sv, "[u]"sv},
            };

            while (!text.empty()) {
                if (text.starts_with('\\') && text.size() > 1 && std::ispunct(static_cast<unsigned char>(text[1]))) {
                    appendLiteral(output, text.substr(1, 1));
                    text.remove_prefix(2);
                    continue;
                }
                if (text.starts_with('`')) {
                    const auto width = std::min(text.find_first_not_of('`'), text.size());
                    const auto delimiter = text.substr(0, width);
                    auto end = text.find(delimiter, width);
                    while (end != std::string_view::npos &&
                           (text[end - 1] == '`' || (end + width < text.size() && text[end + width] == '`'))) {
                        end = text.find(delimiter, end + 1);
                    }
                    if (end != std::string_view::npos) {
                        output += "[code]";
                        appendLiteral(output, text.substr(width, end - width));
                        output += "[/code]";
                        text.remove_prefix(end + width);
                        continue;
                    }
                    appendLiteral(output, delimiter);
                    text.remove_prefix(width);
                    continue;
                }
                if (text.starts_with('[') && appendLink(output, text, depth)) {
                    continue;
                }

                bool matched{};
                for (const auto &[marker, tag] : markers) {
                    if (!text.starts_with(marker) || text.size() <= marker.size() ||
                        whitespace.contains(text[marker.size()])) {
                        continue;
                    }
                    const auto end = findUnescaped(text, marker, marker.size());
                    if (end == std::string_view::npos || end == marker.size() || whitespace.contains(text[end - 1])) {
                        continue;
                    }
                    output += tag;
                    appendInline(output, text.substr(marker.size(), end - marker.size()), depth + 1);
                    if (marker.size() == 3) {
                        output += "[/u][/b]";
                    } else {
                        output += "[/";
                        output += tag[1];
                        output += ']';
                    }
                    text.remove_prefix(end + marker.size());
                    matched = true;
                    break;
                }
                if (!matched) {
                    appendLiteral(output, text.substr(0, 1));
                    text.remove_prefix(1);
                }
            }
        }

        bool appendLink(
            std::string &output,
            std::string_view &text,
            unsigned depth) {
            const auto labelEnd = findUnescaped(text, "]", 1);
            if (labelEnd == std::string_view::npos || !text.substr(labelEnd).starts_with("](")) {
                return false;
            }
            const auto start = labelEnd + 2;
            auto end = start;
            std::size_t nested{};
            for (; end < text.size(); ++end) {
                if (text[end] == '(') {
                    ++nested;
                } else if (text[end] == ')') {
                    if (nested == 0) {
                        break;
                    }
                    --nested;
                }
            }
            if (end == text.size()) {
                return false;
            }
            const auto target = trim(text.substr(start, end - start));
            if (target.empty() || target.find_first_of("[]\r\n") != std::string_view::npos || target.contains('\0')) {
                return false;
            }
            output += "[url=";
            output += target;
            output += ']';
            appendInline(output, text.substr(1, labelEnd - 1), depth + 1);
            output += "[/url]";
            text.remove_prefix(end + 1);
            return true;
        }

        void appendHeading(
            std::string &output,
            std::string_view text,
            std::size_t level) {
            output += std::format("[size={}][b]", Theme::MARKDOWN_HEADING_SIZES[level - 1]);
            appendInline(output, text);
            output += "[/b][/size]\n\n";
        }

        void appendListItem(
            std::string &output,
            std::string_view content,
            std::size_t indent,
            std::size_t marker) {
            for (std::size_t column = 0; column < indent; ++column) {
                output += " ";
            }
            if (marker == 1) {
                output += "• ";
            } else {
                output += content.substr(0, marker);
                output += ' ';
            }
            appendInline(output, trim(content.substr(marker)));
            output += '\n';
        }

        std::string renderMarkdown(std::string_view markdown) {
            std::string output;
            std::string paragraph;
            char fence{};
            std::size_t fenceLength{};
            const auto flushParagraph = [&] {
                if (!paragraph.empty()) {
                    appendInline(output, paragraph);
                    output += "\n\n";
                    paragraph.clear();
                }
            };

            while (!markdown.empty()) {
                const auto end = std::min(markdown.find('\n'), markdown.size());
                auto line = markdown.substr(0, end);
                markdown.remove_prefix(std::min(end + 1, markdown.size()));
                if (line.ends_with('\r')) {
                    line.remove_suffix(1);
                }
                const auto content = trim(line);
                if (fence != '\0') {
                    if (content.size() >= fenceLength && content.find_first_not_of(fence) == std::string_view::npos) {
                        output += "[/code]\n";
                        fence = '\0';
                    } else {
                        const auto first = std::min(line.find_first_not_of(" \t"), line.size());
                        std::size_t column{};
                        for (const auto character : line.substr(0, first)) {
                            const auto spaces = character == '\t' ? 4 - column % 4 : 1;
                            for (std::size_t position = 0; position < spaces; ++position) {
                                output += " ";
                            }
                            column += spaces;
                        }
                        appendLiteral(output, line.substr(first));
                        output += '\n';
                    }
                    continue;
                }
                if (content.empty()) {
                    flushParagraph();
                    continue;
                }
                if (content.starts_with("```") || content.starts_with("~~~")) {
                    flushParagraph();
                    fence = content.front();
                    fenceLength = std::min(content.find_first_not_of(fence), content.size());
                    output += "[code]";
                    continue;
                }
                if (!paragraph.empty() && (content.find_first_not_of('=') == std::string_view::npos ||
                                           content.find_first_not_of('-') == std::string_view::npos)) {
                    appendHeading(output, paragraph, content.front() == '=' ? 1 : 2);
                    paragraph.clear();
                    continue;
                }
                const auto hashes = content.find_first_not_of('#');
                if (content.starts_with('#') && hashes <= Theme::MARKDOWN_HEADING_SIZES.size() &&
                    whitespace.contains(content[hashes])) {
                    flushParagraph();
                    const auto title = trim(content.substr(hashes));
                    const auto last = title.find_last_not_of('#');
                    const auto closing = last != std::string_view::npos && last + 1 < title.size() &&
                                         whitespace.contains(title[last]);
                    appendHeading(output, closing ? trim(title.substr(0, last + 1)) : title, hashes);
                    continue;
                }
                if (content.starts_with('>')) {
                    flushParagraph();
                    output += "│ ";
                    appendInline(output, trim(content.substr(1)));
                    output += '\n';
                    continue;
                }
                const auto numberEnd = content.find_first_not_of("0123456789");
                const auto indent = line.find_first_not_of(whitespace);
                if (content.size() > 1 && std::string_view{"*+-"}.contains(content[0]) &&
                    whitespace.contains(content[1])) {
                    flushParagraph();
                    appendListItem(output, content, indent, 1);
                } else if (
                    numberEnd > 0 && numberEnd < content.size() - 1 &&
                    std::string_view{".)"}.contains(content[numberEnd]) &&
                    whitespace.contains(content[numberEnd + 1])) {
                    flushParagraph();
                    appendListItem(output, content, indent, numberEnd + 1);
                } else {
                    if (!paragraph.empty()) {
                        paragraph += ' ';
                    }
                    paragraph += content;
                }
            }
            flushParagraph();
            if (fence != '\0') {
                output += "[/code]";
            }
            return output;
        }
    }

    MarkdownPreview::MarkdownPreview(std::filesystem::path path)
        : Widget{WIDGET},
          path{std::move(path)} {}

    void MarkdownPreview::onAttach() {
        allowFocus = true;
        const auto background = create<ui::Panel>(ui::Alignment::FILL);
        background->setDrawBackground(true);
        background->setPadding(Theme::MARKDOWN_PREVIEW_PADDING);
        document = background->create<ui::RichTextArea>(Theme::MARKDOWN_PREVIEW_RESOURCE, ui::Alignment::FILL);
        document->setDrawBackground(false);
        document->setResources("");
        const auto updateAppearance = [this, background] {
            background->setResource(
                std::make_shared<ui::StyleResource>("color=" + to_string(Theme::SOURCE_EDITOR_BACKGROUND_COLOR())));
            document->setFonts(nullptr, nullptr, nullptr, loadEditorFont());
            document->setLinkColor(Theme::sourceTokenColor(TokenType::BUILTIN));
            document->setCodeColor(Theme::sourceTokenColor(TokenType::STRING));
            background->refresh();
        };
        updateAppearance();
        subscribe(APPEARANCE_CHANGED, [updateAppearance](const auto &) { updateAppearance(); });
        subscribe(ui::UIEvent::OnLink, document->id, [this](const auto &event) { openLink(event.payload.target); });
        refreshDocument();
    }

    void MarkdownPreview::onDetach() {
        document.reset();
        dirty = true;
    }

    void MarkdownPreview::onShow() { refreshDocument(); }

    void MarkdownPreview::setMarkdown(std::string text) {
        if (markdown != text) {
            markdown = std::move(text);
            dirty = true;
        }
        if (isVisible()) {
            refreshDocument();
        }
    }

    void MarkdownPreview::refreshDocument() {
        if (document && dirty) {
            document->setText(renderMarkdown(markdown));
            dirty = false;
        }
    }

    void MarkdownPreview::openLink(std::string_view target) const {
        if (target.starts_with("https://") || target.starts_with("http://")) {
            openSourceBrowserLink(getNativeWindow().id, target);
            return;
        }
        target = target.substr(0, target.find_first_of("?#"));
        if (target.empty() || target.contains(':')) {
            return;
        }
        const auto relative = std::filesystem::path{std::u8string{target.begin(), target.end()}};
        if (relative.has_root_path()) {
            return;
        }
        const auto file = path.parent_path() / relative;
        std::error_code error;
        if (std::filesystem::is_regular_file(file, error)) {
            ctx().events.pushFrom(getNativeWindow().id, OPEN_SOURCE_FILE, file);
        }
    }
}
