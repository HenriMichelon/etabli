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

module etabli.ui.rich_text_area;

import std;
import etabli.ui.alignment;
import etabli.ui.scroll_bar;
import etabli.utils;
import etabli.ui.core;

namespace etabli::ui {

    RichTextArea::RichTextArea(const std::string &bbcode)
        : Widget{RICHTEXTAREA},
          bbcode{bbcode} {}

    void RichTextArea::setResources(const std::string &resScroll) {
        if (vscroll != nullptr) {
            return;
        }
        bindScrollBar(create<VScrollBar>(resScroll, Alignment::RIGHT));
    }

    void RichTextArea::useExternalScrollBar(const std::shared_ptr<VScrollBar> &scrollBar) {
        if (vscroll || !scrollBar) {
            return;
        }
        externalScrollBar = true;
        bindScrollBar(scrollBar);
        updateScrollBar();
    }

    void RichTextArea::bindScrollBar(const std::shared_ptr<VScrollBar> &scrollBar) {
        vscroll = scrollBar;
        vscroll->setTabStop(false);
        subscribe(UIEvent::OnValueChange, vscroll->id, [this](const EventMessage<UIEventValue> &) { refresh(); });
    }

    void RichTextArea::appendLiteral(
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

    void RichTextArea::eventAttach() {
        const auto &defaultColor = getStyle().getTextColor();
        for (auto *color : {&textColor, &linkColor, &codeColor}) {
            if ((*color == Color{0, 0, 0, 0})) {
                *color = defaultColor;
            }
        }
        layout();
        Widget::eventAttach();
    }

    void RichTextArea::setSize(
        const float width,
        const float height) {
        Widget::setSize(width, height);
        if (getClientRect().width != layoutWidth || textLayoutDirection != getEffectiveLayoutDirection()) {
            layout();
        }
    }

    void RichTextArea::onResize() {
        if (!isAttached()) {
            return;
        }
        if (getClientRect().width != layoutWidth || textLayoutDirection != getEffectiveLayoutDirection()) {
            layout();
        } else {
            updateScrollBar();
        }
    }

    void RichTextArea::eventAspectRatioChanged() {
        Widget::eventAspectRatioChanged();
        layout();
    }

    void RichTextArea::setText(const std::string &bbcode) { setSelectableText(bbcode, {}); }

    void RichTextArea::setSelectableText(
        const std::string &bbcode,
        std::vector<std::size_t> lineIds) {
        this->bbcode = bbcode;
        this->lineIds = std::move(lineIds);
        std::erase_if(selectedLineIds, [this](const auto id) {
            return !std::ranges::binary_search(this->lineIds, id);
        });
        if (selectionAnchor && !std::ranges::binary_search(this->lineIds, *selectionAnchor)) {
            selectionAnchor.reset();
        }
        layout();
    }

    bool RichTextArea::isLineSelected(const std::size_t logicalLine) const {
        return logicalLine < lineIds.size() && selectedLineIds.contains(lineIds[logicalLine]);
    }

    void RichTextArea::setTextColor(const Color &color) {
        textColor = color;
        layout();
    }

    void RichTextArea::setLinkColor(const Color &color) {
        linkColor = color;
        layout();
    }

    void RichTextArea::setCodeColor(const Color &color) {
        codeColor = color;
        layout();
    }

    void RichTextArea::setColorConverter(const ColorConverter &converter) {
        colorConverter = converter;
        layout();
    }

    void RichTextArea::setFonts(
        const std::shared_ptr<Font> &bold,
        const std::shared_ptr<Font> &italic,
        const std::shared_ptr<Font> &boldItalic,
        const std::shared_ptr<Font> &mono) {
        boldFont = bold;
        italicFont = italic;
        boldItalicFont = boldItalic;
        monoFont = mono;
        layout();
    }

    void RichTextArea::setFontScale(const float fontScale) {
        emulatedBoldFont = nullptr;
        Widget::setFontScale(fontScale);
        layout();
    }

    bool RichTextArea::SpanStyle::operator==(const SpanStyle &other) const {
        return (bold == other.bold) && (italic == other.italic) && (underline == other.underline) &&
               (strike == other.strike) && (code == other.code) && (link == other.link) && (target == other.target) &&
               (colored == other.colored) && (color == other.color) && (sizeFactor == other.sizeFactor) &&
               (align == other.align);
    }

    std::vector<RichTextArea::Span> RichTextArea::parse(const std::string &bbcode) {
        auto spans = std::vector<Span>{};
        auto opened = std::vector<std::pair<std::string, SpanStyle>>{};
        auto current = SpanStyle{};
        auto pending = std::string{};

        const auto flush = [&] {
            if (pending.empty()) {
                return;
            }
            spans.push_back({.text = pending, .style = current});
            pending.clear();
        };

        for (auto i = std::size_t{0}; i < bbcode.size();) {
            const auto c = bbcode[i];
            if (c == '\r') {
                i++;
                continue;
            }
            if (c == '\n') {
                flush();
                spans.push_back({.style = current, .lineBreak = true});
                i++;
                continue;
            }
            if (c == '[') {
                const auto end = bbcode.find(']', i + 1);
                if ((end != std::string::npos) && (end > i + 1)) {
                    const auto tag = bbcode.substr(i + 1, end - i - 1);
                    if (tag[0] == '/') {
                        const auto name = etabli::to_lower(tag.substr(1));
                        const auto it = std::ranges::find_if(
                            std::ranges::reverse_view(opened),
                            [&name](const auto &tag) { return tag.first == name; });
                        if (it != opened.rend()) {
                            flush();
                            opened.erase(std::prev(it.base()), opened.end());
                            current = opened.empty() ? SpanStyle{} : opened.back().second;
                            i = end + 1;
                            continue;
                        }
                    } else {
                        const auto separator = tag.find('=');
                        const auto name = etabli::to_lower(
                            separator == std::string::npos ? tag : tag.substr(0, separator));
                        const auto value = separator == std::string::npos ? std::string{} : tag.substr(separator + 1);
                        if (name == "br") {
                            flush();
                            spans.push_back({.style = current, .lineBreak = true});
                            i = end + 1;
                            continue;
                        }
                        auto style = current;
                        if (applyTag(name, value, style)) {
                            flush();
                            opened.emplace_back(name, style);
                            current = style;
                            i = end + 1;
                            continue;
                        }
                    }
                }
                // an unknown or unterminated tag is displayed as-is
            }
            pending += c;
            i++;
        }
        flush();
        return spans;
    }

    bool RichTextArea::applyTag(
        const std::string &name,
        const std::string &value,
        SpanStyle &style) {
        if (name == "b") {
            style.bold = true;
        } else if (name == "i") {
            style.italic = true;
        } else if (name == "u") {
            style.underline = true;
        } else if (name == "s") {
            style.strike = true;
        } else if (name == "code") {
            style.code = true;
        } else if (name == "left") {
            style.align = Align::LEFT;
        } else if (name == "center") {
            style.align = Align::CENTER;
        } else if (name == "right") {
            style.align = Align::RIGHT;
        } else if (name == "url") {
            style.link = true;
            style.underline = true;
            style.target = value;
        } else if (name == "color") {
            if (!parseColor(value, style.color)) {
                return false;
            }
            style.colored = true;
        } else if (name == "size") {
            try {
                const auto size = std::stof(value) / SIZE_REFERENCE;
                style.sizeFactor = std::clamp(size, MIN_SIZE_FACTOR, MAX_SIZE_FACTOR);
            } catch (const std::exception &) {
                return false;
            }
        } else {
            return false;
        }
        return true;
    }

    bool RichTextArea::parseColor(
        const std::string &value,
        Color &color) {
        if (value.empty()) {
            return false;
        }
        if (value[0] == '#') {
            const auto digits = value.substr(1);
            if ((digits.size() != 3) && (digits.size() != 6) && (digits.size() != 8)) {
                return false;
            }
            if (digits.find_first_not_of("0123456789abcdefABCDEF") != std::string::npos) {
                return false;
            }
            const auto step = digits.size() == 3 ? 1 : 2;
            const auto component = [&digits, step](const std::size_t index) {
                const auto part = digits.substr(index * step, step);
                const auto v = std::stoi(step == 1 ? part + part : part, nullptr, 16);
                return static_cast<float>(v) / 255.0f;
            };
            color = {component(0), component(1), component(2), digits.size() == 8 ? component(3) : 1.0f};
            return true;
        }
        if (value.find(',') != std::string::npos) {
            auto components = std::vector<float>{};
            auto stream = std::istringstream{value};
            auto part = std::string{};
            while (std::getline(stream, part, ',')) {
                try {
                    components.push_back(std::stof(part));
                } catch (const std::exception &) {
                    return false;
                }
            }
            if ((components.size() != 3) && (components.size() != 4)) {
                return false;
            }
            color = {components[0], components[1], components[2], components.size() == 4 ? components[3] : 1.0f};
            return true;
        }
        return namedColor(etabli::to_lower(value), color);
    }

    bool RichTextArea::namedColor(
        const std::string &name,
        Color &color) {
        static const auto colors = std::unordered_map<std::string, Color>{
            {"black", {0.0f, 0.0f, 0.0f, 1.0f}},   {"silver", {0.75f, 0.75f, 0.75f, 1.0f}},
            {"gray", {0.50f, 0.50f, 0.50f, 1.0f}}, {"grey", {0.50f, 0.50f, 0.50f, 1.0f}},
            {"white", {1.0f, 1.0f, 1.0f, 1.0f}},   {"maroon", {0.50f, 0.0f, 0.0f, 1.0f}},
            {"red", {1.0f, 0.0f, 0.0f, 1.0f}},     {"purple", {0.50f, 0.0f, 0.50f, 1.0f}},
            {"fuchsia", {1.0f, 0.0f, 1.0f, 1.0f}}, {"green", {0.0f, 0.50f, 0.0f, 1.0f}},
            {"lime", {0.0f, 1.0f, 0.0f, 1.0f}},    {"olive", {0.50f, 0.50f, 0.0f, 1.0f}},
            {"yellow", {1.0f, 1.0f, 0.0f, 1.0f}},  {"navy", {0.0f, 0.0f, 0.50f, 1.0f}},
            {"blue", {0.0f, 0.0f, 1.0f, 1.0f}},    {"teal", {0.0f, 0.50f, 0.50f, 1.0f}},
            {"aqua", {0.0f, 1.0f, 1.0f, 1.0f}},    {"cyan", {0.0f, 1.0f, 1.0f, 1.0f}},
            {"magenta", {1.0f, 0.0f, 1.0f, 1.0f}}, {"orange", {1.0f, 0.65f, 0.0f, 1.0f}},
        };
        const auto it = colors.find(name);
        if (it == colors.end()) {
            return false;
        }
        color = it->second;
        return true;
    }

    std::shared_ptr<Font> RichTextArea::fontFor(const SpanStyle &style) {
        if (style.code && monoFont) {
            return monoFont;
        }
        if (style.bold && style.italic && boldItalicFont) {
            return boldItalicFont;
        }
        if (style.bold && boldFont) {
            return boldFont;
        }
        if (style.italic && italicFont) {
            return italicFont;
        }
        if (style.bold) {
            if (!emulatedBoldFont) {
                emulatedBoldFont = getFont()->clone();
                emulatedBoldFont->setOutlineThreshold(
                    std::max(MIN_BOLD_THRESHOLD, getFont()->getOutlineThreshold() - BOLD_THRESHOLD_DELTA));
            }
            return emulatedBoldFont;
        }
        return getFont();
    }

    float RichTextArea::scaleFor(const SpanStyle &style) const { return getFontScale() * style.sizeFactor; }

    Color RichTextArea::colorFor(const SpanStyle &style) const {
        if (style.colored) {
            return colorConverter ? colorConverter(style.color) : style.color;
        }
        if (style.link) {
            return linkColor;
        }
        if (style.code) {
            return codeColor;
        }
        return textColor;
    }

    float RichTextArea::measure(
        const std::string &text,
        const SpanStyle &style) {
        if (text.empty()) {
            return 0.0f;
        }
        return fontFor(style)
                   ->getSize(text, scaleFor(style), style.code ? TextDirection::LTR : getEffectiveLayoutDirection())
                   .x /
               getAspectRatio();
    }

    float RichTextArea::heightOf(const SpanStyle &style) { return fontFor(style)->getSize("Ag", scaleFor(style)).y; }

    std::size_t RichTextArea::nextCharacter(
        const std::string &text,
        const std::size_t position) {
        auto next = position + 1;
        while ((next < text.size()) && ((static_cast<unsigned char>(text[next]) & 0xC0) == 0x80)) {
            next++;
        }
        return next;
    }

    std::vector<std::string> RichTextArea::split(const std::string &text) {
        auto pieces = std::vector<std::string>{};
        auto start = std::size_t{0};
        while (start < text.size()) {
            const auto blank = std::isspace(static_cast<unsigned char>(text[start])) != 0;
            auto end = start;
            while ((end < text.size()) && ((std::isspace(static_cast<unsigned char>(text[end])) != 0) == blank)) {
                end++;
            }
            pieces.push_back(text.substr(start, end - start));
            start = end;
        }
        return pieces;
    }

    Rect RichTextArea::getClientRect() const {
        auto client = rect;
        const auto hmargin = hborder + padding;
        const auto vmargin = vborder + padding;
        client.x += hmargin;
        client.y += vmargin;
        client.width = std::max(0.0f, client.width - 2 * hmargin);
        client.height = std::max(0.0f, client.height - 2 * vmargin);
        if (vscroll != nullptr && !externalScrollBar) {
            client.width = std::max(0.0f, client.width - vscroll->getWidth());
            if (getEffectiveLayoutDirection() == TextDirection::RTL) {
                client.x += vscroll->getWidth();
            }
        }
        return client;
    }

    void RichTextArea::layout() {
        if (!isAttached()) {
            return;
        }
        lines.clear();
        contentHeight = 0.0f;
        const auto maxWidth = getClientRect().width;
        layoutWidth = maxWidth;
        textLayoutDirection = getEffectiveLayoutDirection();
        if (maxWidth <= 0.0f) {
            updateScrollBar();
            return;
        }

        struct Piece {
            std::string text;
            SpanStyle style;
        };
        auto pieces = std::vector<Piece>{};
        auto width = 0.0f;
        auto align = Align::START;
        auto blanks = std::string{};
        auto blanksStyle = SpanStyle{};

        const auto append = [&pieces](const std::string &text, const SpanStyle &style) {
            if (!pieces.empty() && (pieces.back().style == style)) {
                pieces.back().text += text;
            } else {
                pieces.push_back({.text = text, .style = style});
            }
        };

        std::size_t logicalLine{};
        const auto endLine = [&] {
            while (!pieces.empty()) {
                auto &last = pieces.back().text;
                const auto end = last.find_last_not_of(" \t");
                if (end != std::string::npos) {
                    last.erase(end + 1);
                    break;
                }
                pieces.pop_back();
            }
            auto line = Line{.top = contentHeight, .align = align, .logicalLine = logicalLine};
            std::string paragraph;
            for (const auto &piece : pieces) {
                paragraph += piece.text;
            }
            for (const auto &run : Font::visualRuns(paragraph, getEffectiveLayoutDirection())) {
                std::vector<Chunk> chunks;
                uint32 offset = 0;
                for (const auto &[text, style] : pieces) {
                    const auto begin = std::max(offset, run.begin);
                    const auto end = std::min(offset + static_cast<uint32>(text.size()), run.end);
                    if (begin < end) {
                        auto chunk = Chunk{
                            .text = paragraph.substr(begin, end - begin),
                            .font = fontFor(style),
                            .color = colorFor(style),
                            .fontScale = scaleFor(style),
                            .height = heightOf(style),
                            .underline = style.underline,
                            .strike = style.strike,
                            .link = style.link ? (style.target.empty() ? text : style.target) : std::string{},
                            .direction = style.code ? TextDirection::LTR : run.direction,
                        };
                        chunk.width = static_cast<float>(
                                          chunk.font->getSize(chunk.text, chunk.fontScale, chunk.direction).x) /
                                      getAspectRatio();
                        line.width += chunk.width;
                        line.height = std::max(line.height, chunk.height);
                        chunks.push_back(std::move(chunk));
                    }
                    offset += static_cast<uint32>(text.size());
                }
                if (run.direction == TextDirection::RTL) {
                    std::ranges::reverse(chunks);
                }
                for (auto &chunk : chunks) {
                    line.chunks.push_back(std::move(chunk));
                }
            }
            if (line.height == 0.0f) {
                line.height = heightOf(SpanStyle{});
            }
            auto x = 0.0f;
            if (line.align == Align::CENTER) {
                x = (maxWidth - line.width) / 2;
            } else if (
                line.align == Align::RIGHT ||
                (line.align == Align::START && getEffectiveLayoutDirection() == TextDirection::RTL)) {
                x = maxWidth - line.width;
            }
            for (auto &chunk : line.chunks) {
                chunk.x = x;
                x += chunk.width;
            }
            contentHeight += line.height + LINE_SPACING;
            lines.push_back(std::move(line));
            pieces.clear();
            width = 0.0f;
            align = Align::START;
        };

        for (const auto &span : parse(bbcode)) {
            if (span.lineBreak) {
                blanks.clear();
                if (pieces.empty()) {
                    align = span.style.align;
                }
                endLine();
                ++logicalLine;
                continue;
            }
            for (const auto &piece : split(span.text)) {
                if (std::isspace(static_cast<unsigned char>(piece[0])) != 0) {
                    if (!pieces.empty()) {
                        blanks += piece;
                        blanksStyle = span.style;
                    }
                    continue;
                }
                auto word = piece;
                while (!word.empty()) {
                    const auto blanksWidth = measure(blanks, blanksStyle);
                    const auto wordWidth = measure(word, span.style);
                    if (pieces.empty()) {
                        align = span.style.align;
                    }
                    if ((width + blanksWidth + wordWidth) <= maxWidth) {
                        if (!blanks.empty()) {
                            append(blanks, blanksStyle);
                            width += blanksWidth;
                            blanks.clear();
                        }
                        append(word, span.style);
                        width += wordWidth;
                        break;
                    }
                    if (!pieces.empty()) {
                        blanks.clear();
                        endLine();
                        continue;
                    }
                    auto cut = std::size_t{0};
                    auto fitted = std::size_t{0};
                    while (cut < word.size()) {
                        const auto next = nextCharacter(word, cut);
                        if (measure(word.substr(0, next), span.style) > maxWidth) {
                            break;
                        }
                        fitted = next;
                        cut = next;
                    }
                    if (fitted == 0) {
                        fitted = nextCharacter(word, 0);
                    }
                    append(word.substr(0, fitted), span.style);
                    word = word.substr(fitted);
                    endLine();
                }
            }
        }
        if (!pieces.empty() ||
            (logicalLine < lineIds.size() && (lines.empty() || lines.back().logicalLine != logicalLine))) {
            endLine();
        }
        if (contentHeight > 0.0f) {
            contentHeight -= LINE_SPACING;
        }
        updateScrollBar();
        refresh();
    }

    void RichTextArea::updateScrollBar() const {
        if (vscroll == nullptr) {
            return;
        }
        const auto hidden = std::max(0.0f, contentHeight - getClientRect().height);
        vscroll->setMin(0.0f);
        vscroll->setMax(hidden);
        const auto &font = getFont();
        const auto lineHeight = font ? font->getSize("Ag", getFontScale()).y : 0.0f;
        vscroll->setStep(std::max(1.0f, lineHeight * WHEEL_STEP / ScrollBar::WHEELSTEP_MUX));
        vscroll->setVisible(hidden > 0.0f);
        if (vscroll->getValue() > hidden) {
            vscroll->setValue(hidden);
        }
    }

    float RichTextArea::getScrollOffset() const { return vscroll == nullptr ? 0.0f : vscroll->getValue(); }

    void RichTextArea::scrollToTop() const {
        if (vscroll) {
            vscroll->setValue(vscroll->getMin());
        }
    }

    void RichTextArea::scrollToBottom() const {
        if (vscroll) {
            vscroll->setValue(vscroll->getMax());
        }
    }

    bool RichTextArea::onMouseDown(
        const MouseButton button,
        const float x,
        const float y) {
        if (scrollWithWheel(button, x, y, 1.0f)) {
            return true;
        }
        if (button != MouseButton::left) {
            return false;
        }
        if (lineIds.empty()) {
            return clickLink(x, y);
        }

        const auto client = getClientRect();
        if (!client.contains(x, y)) {
            return false;
        }
        const auto control = getNativeWindow().getInputModifiers().ctrl;
        const auto shift = getNativeWindow().getInputModifiers().shift;
        if (!control && !shift && clickLink(x, y)) {
            return true;
        }
        selectLine(y, control, shift);
        return true;
    }

    void RichTextArea::selectLine(
        const float y,
        const bool control,
        const bool shift) {
        const auto client = getClientRect();
        const auto offset = client.y + client.height + getScrollOffset() - y;
        const auto line = std::ranges::find_if(lines, [offset](const auto &candidate) {
            return offset >= candidate.top && offset < candidate.top + candidate.height + LINE_SPACING;
        });
        if (line == lines.end() || line->logicalLine >= lineIds.size()) {
            selectedLineIds.clear();
            selectionAnchor.reset();
        } else {
            const auto id = lineIds[line->logicalLine];
            if (!control) {
                selectedLineIds.clear();
            }
            if (shift && selectionAnchor) {
                const auto [first, last] = std::minmax(id, *selectionAnchor);
                selectedLineIds.insert(
                    std::ranges::lower_bound(lineIds, first),
                    std::ranges::upper_bound(lineIds, last));
            } else {
                if (!control || selectedLineIds.erase(id) == 0) {
                    selectedLineIds.insert(id);
                }
                selectionAnchor = id;
            }
        }
        refresh();
    }

    bool RichTextArea::onMouseUp(
        const MouseButton button,
        const float x,
        const float y) {
        return scrollWithWheel(button, x, y, -1.0f);
    }

    bool RichTextArea::scrollWithWheel(
        const MouseButton button,
        const float x,
        const float y,
        const float notches) const {
        if ((button != MouseButton::wheel) || (vscroll == nullptr)) {
            return false;
        }
        if (!isVisible() || !getRect().contains(x, y)) {
            return false;
        }
        vscroll->scrollByWheel(notches);
        return true;
    }

    bool RichTextArea::clickLink(
        const float x,
        const float y) const {
        const auto client = getClientRect();
        if (!client.contains(x, y)) {
            return false;
        }
        const auto top = client.y + client.height + getScrollOffset();
        for (const auto &line : lines) {
            const auto bottom = top - line.top - line.height;
            if ((y < bottom) || (y >= (bottom + line.height))) {
                continue;
            }
            for (const auto &chunk : line.chunks) {
                if (chunk.link.empty()) {
                    continue;
                }
                const auto left = client.x + chunk.x;
                if ((x >= left) && (x < (left + chunk.width))) {
                    ctx().events.push(UIEvent::OnLink, {.target = chunk.link}, id);
                    return true;
                }
            }
            return false;
        }
        return false;
    }

}
