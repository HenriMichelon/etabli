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

module etabli.edit.sources.source_editor_widget;

import std;
import etabli.edit.events;
import etabli.edit.keymap;
import etabli.edit.sources.debug_actions;
import etabli.edit.ui.theme;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.window_event;
import etabli.edit.sources.indentation;
import etabli.edit.sources.indentation_defaults;
import etabli.edit.sources.indentations;
import etabli.edit.sources.syntax;
import etabli.edit.sources.syntax_cmake;
import etabli.edit.sources.syntax_cpp;
import etabli.edit.sources.syntax_css;
import etabli.edit.sources.syntax_dart;
import etabli.edit.sources.syntax_desktop;
import etabli.edit.sources.syntax_diff;
import etabli.edit.sources.syntax_dox;
import etabli.edit.sources.syntax_env;
import etabli.edit.sources.syntax_go;
import etabli.edit.sources.syntax_go_mod;
import etabli.edit.sources.syntax_html;
import etabli.edit.sources.syntax_http;
import etabli.edit.sources.syntax_ignore;
import etabli.edit.sources.syntax_js;
import etabli.edit.sources.syntax_json;
import etabli.edit.sources.syntax_log;
import etabli.edit.sources.syntax_lua;
import etabli.edit.sources.syntax_markdown;
import etabli.edit.sources.syntax_postgre_sql;
import etabli.edit.sources.syntax_python;
import etabli.edit.sources.syntax_slang;
import etabli.edit.sources.syntax_svg;
import etabli.edit.sources.syntax_toml;
import etabli.edit.sources.syntax_xml;
import etabli.edit.sources.syntax_yaml;
import etabli.context;
import etabli.edit.sources.lsp_client;
import etabli.locale;
import etabli.native_window;
import etabli.ui.menu;
import etabli.ui.scroll_bar;
import etabli.edit.sources.editor_font;
import etabli.edit.sources.syntax_highlighters;
import etabli.resources.font;

namespace etabli::edit {
    using namespace etabli::ui;

    void TextEditor::registerDefaultHighlighters() {
        [[maybe_unused]] static const auto registered = [] {
            SyntaxHighlighters::add(std::make_shared<LuaSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<CppSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<DiffSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<DoxSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<DartSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<DesktopSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<EnvSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<GoSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<GoModSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<PythonSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<JsSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<JsonSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<HttpSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<YamlSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<TomlSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<PostgreSqlSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<SlangSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<CMakeSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<IgnoreSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<MarkdownSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<SvgSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<XmlSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<HtmlSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<CssSyntaxHighlighter>());
            SyntaxHighlighters::add(std::make_shared<LogSyntaxHighlighter>());
            return true;
        }();
    }

    etabli::Color TextEditor::tokenColor(const TokenType type) { return Theme::sourceTokenColor(type); }

    bool TextEditor::isContinuation(const char c) { return (static_cast<unsigned char>(c) & 0xC0) == 0x80; }

    std::size_t TextEditor::previousChar(
        const std::string &line,
        const std::size_t index) {
        if (index == 0) {
            return 0;
        }
        auto position = index - 1;
        while ((position > 0) && isContinuation(line[position])) {
            position--;
        }
        return position;
    }

    std::size_t TextEditor::nextChar(
        const std::string &line,
        const std::size_t index) {
        if (index >= line.size()) {
            return line.size();
        }
        auto position = index + 1;
        while ((position < line.size()) && isContinuation(line[position])) {
            position++;
        }
        return position;
    }

    bool TextEditor::isWordChar(const char c) {
        return (c == '_') || (std::isalnum(static_cast<unsigned char>(c)) != 0);
    }

    bool TextEditor::isSpaceChar(const char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }

    bool TextEditor::isSymbolChar(const char c) { return !isWordChar(c) && !isSpaceChar(c); }
    std::vector<std::string> TextEditor::splitLines(const std::string &text) {
        auto result = std::vector<std::string>{};
        auto current = std::string{};
        for (const auto c : text) {
            if (c == '\n') {
                result.push_back(current);
                current.clear();
            } else if (c != '\r') {
                current += c;
            }
        }
        result.push_back(current);
        return result;
    }

    std::size_t TextEditor::leadingIndentSize(
        const std::string_view line,
        const std::size_t tabSize) {
        if (line.empty()) {
            return 0;
        }
        if (line.front() == '\t') {
            return 1;
        }
        auto size = std::size_t{0};
        while ((size < tabSize) && (size < line.size()) && (line[size] == ' ')) {
            size++;
        }
        return size;
    }

    TextEditor::TextEditor(const GitMarkerColors &gitPalette)
        : Widget{WIDGET},
          gitPalette{gitPalette} {
        customDraw = true;
        allowFocus = true;
        consumeMouseEvent = true;
        mouseMoveOnFocus = true;
        redrawOnMouseMove = true;
        drawBackground = false;
        registerDefaultHighlighters();
        registerDefaultIndentations();
    }

    void TextEditor::onAttach() {
        setPadding(0.0f);
        setFont(loadEditorFont());
        setFontScale(getSourceEditorFontScale());
        subscribe(APPEARANCE_CHANGED, [this](const auto &event) {
            gitPalette = event.payload.GIT_MARKERS;
            setFont(loadEditorFont());
            setFontScale(getSourceEditorFontScale());
            onResize();
            refresh();
        });
        vScroll = create<VScrollBar>(Alignment::RIGHT);
        hScroll = create<HScrollBar>(Alignment::BOTTOM);
        textArea = create<Widget>(Alignment::FILL);
        vScroll->setStep(1.0f);
        hScroll->setStep(1.0f);
        textArea->setDrawBackground(false);
        textArea->setConsumeMouseEvent(false);
        const auto onScroll = [this](const EventMessage<UIEventValue> &) {
            dismissCompletion();
            dismissHover();
            updateDefinitionHover();
            refresh();
        };
        const auto nativeId = getNativeWindow().id;
        subscribe(KeyEvent::KEY_PRESSED, [this, nativeId](const auto &event) {
            if (event.windowId == nativeId && !isFocused()) {
                updateDefinitionControl(event.payload.code, true);
            }
        });
        subscribe(KeyEvent::KEY_RELEASED, [this, nativeId](const auto &event) {
            if (event.windowId == nativeId && !isFocused()) {
                updateDefinitionControl(event.payload.code, false);
            }
        });
        subscribe(UIEvent::OnValueChange, vScroll->id, onScroll);
        subscribe(UIEvent::OnValueChange, hScroll->id, onScroll);
        updateMetrics();
        updateScrollBars();
    }
    void TextEditor::onDetach() {
        updateTextCursor(false);
        definitionPointer.reset();
        definitionControlKeys = 0;
        definitionControlHeld = false;
        dismissDefinitionHover();
        dismissCompletion();
        dismissHover();
        textArea.reset();
        vScroll.reset();
        hScroll.reset();
        selecting = false;
    }

    void TextEditor::onResize() {
        dismissDefinitionHover();
        dismissCompletion();
        dismissHover();
        updateMetrics();
        updateScrollBars();
        ensureCaretVisible();
        if (centerCaretPending) {
            centerCaretVertically();
        }
    }

    void TextEditor::onGotFocus() { refresh(); }

    void TextEditor::onLostFocus() {
        definitionPointer.reset();
        definitionControlKeys = 0;
        definitionControlHeld = false;
        dismissDefinitionHover();
        dismissCompletion();
        dismissHover();
        selecting = false;
        refresh();
    }

    void TextEditor::setText(
        const std::string &text,
        const bool preserveView) {
        const auto oldCaret = caret;
        const auto vertical = vScroll ? vScroll->getValue() : 0.0f;
        const auto horizontal = hScroll ? hScroll->getValue() : 0.0f;
        const auto couldUndo = canUndo();
        dismissDefinitionHover();
        dismissCompletion();
        dismissHover();
        ++textRevision;
        selecting = false;
        clickCount = 0;
        lines = splitLines(text);
        caret = {};
        anchor = {};
        goalColumn = 0;
        lastEdit = EditKind::NONE;
        lastEditCaret = {};
        undoStack.clear();
        redoStack.clear();
        modified = false;
        if (preserveView) {
            caret = clampPosition(oldCaret);
            anchor = caret;
            goalColumn = columnOf(lines[caret.line], caret.column);
        }
        rebuildHighlighting();
        recomputeLongestLine();
        if (isAttached()) {
            updateMetrics();
            updateScrollBars();
            if (vScroll != nullptr) {
                vScroll->setValue(preserveView ? vertical : 0.0f);
            }
            if (hScroll != nullptr) {
                hScroll->setValue(preserveView ? horizontal : 0.0f);
            }
            refresh();
        }
        notifyUndoAvailability(couldUndo);
        if (onCaretMove) {
            onCaretMove();
        }
    }

    void TextEditor::replaceText(const std::string &text) {
        if (readOnly || text == getText()) {
            return;
        }
        pushUndo(EditKind::OTHER);
        lines = splitLines(text);
        linesInfo.resize(lines.size());
        caret = clampPosition(caret);
        anchor = caret;
        recomputeLongestLine();
        textChanged(0, lines.size());
        caretMoved();
    }

    void TextEditor::normalizeForSave() {
        if (readOnly) {
            return;
        }
        auto normalized = lines;
        for (auto &line : normalized) {
            const auto end = line.find_last_not_of(" \t");
            line.erase(end == std::string::npos ? 0 : end + 1);
        }
        if ((normalized.size() == 1) || !normalized.back().empty()) {
            normalized.emplace_back();
        }
        if (normalized == lines) {
            return;
        }
        pushUndo(EditKind::OTHER);
        lines = std::move(normalized);
        linesInfo.resize(lines.size());
        caret = clampPosition(caret);
        anchor = clampPosition(anchor);
        recomputeLongestLine();
        textChanged(0, lines.size());
        caretMoved();
    }

    std::string TextEditor::getText() const {
        auto text = std::string{};
        for (auto index = std::size_t{0}; index < lines.size(); index++) {
            if (index > 0) {
                text += '\n';
            }
            text += lines[index];
        }
        return text;
    }

    const std::string &TextEditor::getLine(const std::size_t index) const {
        static const auto empty = std::string{};
        return index < lines.size() ? lines[index] : empty;
    }

    void TextEditor::clear() { setText(""); }
    void TextEditor::setFileName(const std::string &fileName) {
        this->fileName = fileName;
        setHighlighter(SyntaxHighlighters::byFileName(fileName));
    }

    void TextEditor::setLanguage(const std::string &language) {
        setHighlighter(SyntaxHighlighters::byLanguage(language));
    }

    const std::string &TextEditor::getLanguage() const {
        static const std::string none;
        return highlighter == nullptr ? none : highlighter->getLanguage();
    }

    void TextEditor::setHighlighter(const std::shared_ptr<SyntaxHighlighter> &highlighter) {
        this->highlighter = highlighter;
        indentation = Indentations::byLanguage(getLanguage());
        rebuildHighlighting();
        if (isAttached()) {
            updateScrollBars();
            refresh();
        }
    }

    void TextEditor::setModified(const bool modified) { this->modified = modified; }

    void TextEditor::setReadOnly(const bool readOnly) {
        const auto couldUndo = canUndo();
        this->readOnly = readOnly;
        notifyUndoAvailability(couldUndo);
        if (isAttached()) {
            refresh();
        }
    }

    void TextEditor::setGitLineMarkers(std::vector<GitLineChange> markers) {
        if (gitLineMarkers == markers) {
            return;
        }
        const auto resized = gitLineMarkers.empty() != markers.empty();
        gitLineMarkers = std::move(markers);
        if (isAttached()) {
            if (gitHoverLine) {
                dismissHover();
            }
            if (resized) {
                updateMetrics();
                updateScrollBars();
                ensureCaretVisible();
            }
            refresh();
        }
    }

    void TextEditor::setOnBreakpointToggle(std::function<void(std::size_t)> callback) {
        onBreakpointToggle = std::move(callback);
    }

    void TextEditor::setDebugMarkers(DebugSourceMarkers markers) {
        const auto resize = debugMarkers.enabled != markers.enabled;
        if (!resize && debugMarkers.breakpoints == markers.breakpoints &&
            debugMarkers.executionLine == markers.executionLine) {
            return;
        }
        debugMarkers = std::move(markers);
        if (isAttached()) {
            if (resize) {
                updateMetrics();
                updateScrollBars();
            }
            refresh();
        }
    }

    void TextEditor::setLineNumbers(const bool show) {
        if (lineNumbers == show) {
            return;
        }
        lineNumbers = show;
        if (isAttached()) {
            updateMetrics();
            updateScrollBars();
            refresh();
        }
    }

    void TextEditor::setTabSize(const std::size_t size) {
        if ((size == 0) || (tabSize == size)) {
            return;
        }
        tabSize = size;
        recomputeLongestLine();
        if (isAttached()) {
            updateScrollBars();
            refresh();
        }
    }

    void TextEditor::rebuildHighlighting() {
        linesInfo.assign(lines.size(), LineInfo{});
        updateHighlighting(0, lines.size());
    }

    void TextEditor::updateHighlighting(
        const std::size_t from,
        const std::size_t count) {
        if (linesInfo.size() != lines.size()) {
            linesInfo.resize(lines.size());
        }
        if (highlighter == nullptr) {
            for (auto &info : linesInfo) {
                info.tokens.clear();
                info.state = SyntaxHighlighter::STATE_NONE;
            }
            return;
        }
        if (from >= lines.size()) {
            return;
        }
        auto state = linesInfo[from].state;
        const auto last = std::min(from + std::max(count, std::size_t{1}), lines.size());
        for (auto index = from; index < lines.size(); index++) {
            if ((index >= last) && (linesInfo[index].state == state)) {
                break;
            }
            linesInfo[index].state = state;
            linesInfo[index].tokens.clear();
            state = highlighter->tokenize(lines[index], state, linesInfo[index].tokens);
        }
    }

    void TextEditor::textChanged(
        const std::size_t from,
        const std::size_t count) {
        dismissCompletion();
        dismissHover();
        dismissDefinitionHover();
        diagnostics.clear();
        ++textRevision;
        updateHighlighting(from, count);
        updateLongestLine(from, from + count);
        modified = true;
        if (isAttached()) {
            updateMetrics();
            updateScrollBars();
            refresh();
        }
        if (onTextChange) {
            onTextChange();
        }
    }

    void TextEditor::updateLongestLine(
        const std::size_t from,
        const std::size_t to) {
        for (auto index = from; (index < to) && (index < lines.size()); index++) {
            longestLine = std::max(longestLine, columnOf(lines[index], lines[index].size()));
        }
    }

    void TextEditor::recomputeLongestLine() {
        longestLine = 0;
        for (const auto &line : lines) {
            longestLine = std::max(longestLine, columnOf(line, line.size()));
        }
    }

    void TextEditor::updateMetrics() {
        if (!isAttached()) {
            return;
        }
        const auto &font = getFont();
        if (font == nullptr) {
            lineHeight = 0.0f;
            charWidth = 0.0f;
            return;
        }
        const auto scale = getFontScale();
        lineHeight = font->getSize("Ag", scale).y * LINE_HEIGHT_SCALE;
        charWidth = font->getWidth('M', scale) / getAspectRatio();
        breakpointGutterWidth = debugMarkers.enabled ? Theme::BREAKPOINT_GUTTER_COLUMNS * charWidth : 0.0f;
        gutterWidth = breakpointGutterWidth;
        if (lineNumbers) {
            const auto digits = std::to_string(lines.size()).size();
            gutterWidth += static_cast<float>(digits) * charWidth + 2.0f * GUTTER_PADDING / getAspectRatio();
        }
        const auto &area = textArea == nullptr ? rect : textArea->getRect();
        const auto markerWidth = gitLineMarkers.empty() ? 0.0f : std::min(charWidth, area.width);
        codeRect = {area.x + gutterWidth, area.y, std::max(0.0f, area.width - gutterWidth - markerWidth), area.height};
        gitMarkerRect = {area.x + area.width - markerWidth, area.y, markerWidth, area.height};
    }

    void TextEditor::updateScrollBars() const {
        if ((vScroll == nullptr) || (hScroll == nullptr)) {
            return;
        }
        const auto rows = visibleLines();
        vScroll->setMax(lines.size() > rows ? static_cast<float>(lines.size() - rows) : 0.0f);
        const auto columns = visibleColumns();
        hScroll->setMax(longestLine > columns ? static_cast<float>(longestLine - columns) : 0.0f);
    }

    std::size_t TextEditor::visibleLines() const {
        if (lineHeight <= 0.0f) {
            return 0;
        }
        return static_cast<std::size_t>(codeRect.height / lineHeight);
    }

    std::size_t TextEditor::visibleColumns() const {
        if (charWidth <= 0.0f) {
            return 0;
        }
        return static_cast<std::size_t>(codeRect.width / charWidth);
    }

    std::size_t TextEditor::firstLine() const {
        if (vScroll == nullptr) {
            return 0;
        }
        return std::min(static_cast<std::size_t>(std::max(0.0f, std::floor(vScroll->getValue()))), lines.size() - 1);
    }

    std::size_t TextEditor::documentLine(const std::size_t line) const { return std::min(line, lines.size() - 1); }

    std::size_t TextEditor::firstColumn() const {
        if (hScroll == nullptr) {
            return 0;
        }
        return static_cast<std::size_t>(std::max(0.0f, std::floor(hScroll->getValue())));
    }

    std::size_t TextEditor::columnOf(
        const std::string &line,
        const std::size_t index) const {
        auto column = std::size_t{0};
        for (auto position = std::size_t{0}; (position < line.size()) && (position < index); position++) {
            const auto c = line[position];
            if (isContinuation(c)) {
                continue;
            }
            column += (c == '\t') ? (tabSize - (column % tabSize)) : 1;
        }
        return column;
    }

    std::size_t TextEditor::indexOf(
        const std::string &line,
        const std::size_t column) const {
        auto current = std::size_t{0};
        for (auto position = std::size_t{0}; position < line.size(); position++) {
            const auto c = line[position];
            if (isContinuation(c)) {
                continue;
            }
            if (current >= column) {
                return position;
            }
            current += (c == '\t') ? (tabSize - (current % tabSize)) : 1;
        }
        return line.size();
    }

    TextEditor::DisplayLine TextEditor::expand(const std::string &line) const {
        auto display = DisplayLine{};
        display.text.reserve(line.size());
        display.columns.reserve(line.size() + 1);
        display.offsets.reserve(line.size() + 1);
        auto column = std::size_t{0};
        for (const auto c : line) {
            display.columns.push_back(column);
            if (isContinuation(c)) {
                display.text += c;
                continue;
            }
            if (c == '\t') {
                const auto spaces = tabSize - (column % tabSize);
                for (auto space = std::size_t{0}; space < spaces; space++) {
                    display.offsets.push_back(display.text.size());
                    display.text += ' ';
                }
                column += spaces;
            } else {
                display.offsets.push_back(display.text.size());
                display.text += c;
                column++;
            }
        }
        display.columns.push_back(column);
        display.offsets.push_back(display.text.size());
        return display;
    }

    TextEditor::Position TextEditor::positionAt(
        const float x,
        const float y) const {
        if ((lineHeight <= 0.0f) || (charWidth <= 0.0f)) {
            return caret;
        }
        const auto top = codeRect.y + codeRect.height;
        const auto row = static_cast<int>(std::floor((top - y) / lineHeight));
        const auto line = documentLine(firstLine() + static_cast<std::size_t>(std::max(0, row)));
        const auto offset = std::max(0.0f, std::round((x - codeRect.x) / charWidth));
        return {line, indexOf(lines[line], firstColumn() + static_cast<std::size_t>(offset))};
    }

    TextEditor::Position TextEditor::clampPosition(const Position &position) const {
        auto result = position;
        result.line = std::min(result.line, lines.size() - 1);
        const auto &line = lines[result.line];
        result.column = std::min(result.column, line.size());
        while ((result.column > 0) && isContinuation(line[result.column])) {
            result.column--;
        }
        return result;
    }

    TextEditor::Position TextEditor::endPosition() const { return {lines.size() - 1, lines.back().size()}; }

    TextEditor::Position TextEditor::wordBoundary(
        const Position &from,
        const bool forward) const {
        const auto position = clampPosition(from);
        const auto &line = lines[position.line];
        if (forward) {
            if (position.column >= line.size()) {
                return (position.line + 1) < lines.size() ? Position{position.line + 1, 0} : position;
            }
            auto index = position.column;
            while ((index < line.size()) && !isWordChar(line[index])) {
                index++;
            }
            while ((index < line.size()) && isWordChar(line[index])) {
                index++;
            }
            return {position.line, index};
        }
        if (position.column == 0) {
            return position.line > 0 ? Position{position.line - 1, lines[position.line - 1].size()} : position;
        }
        auto index = position.column;
        while ((index > 0) && !isWordChar(line[index - 1])) {
            index--;
        }
        while ((index > 0) && isWordChar(line[index - 1])) {
            index--;
        }
        return {position.line, index};
    }

    void TextEditor::setCaret(
        const Position &position,
        const bool extendSelection,
        const bool navigate) {
        const auto previous = caret;
        moveCaret(position, extendSelection);
        if (navigate && !extendSelection && previous != caret && onNavigation) {
            onNavigation(previous, caret);
        }
        goalColumn = columnOf(lines[caret.line], caret.column);
    }

    void TextEditor::moveCaret(
        const Position &position,
        const bool extend) {
        centerCaretPending = false;
        caret = clampPosition(position);
        if (!extend) {
            anchor = caret;
        }
        ensureCaretVisible();
        caretMoved();
    }

    void TextEditor::caretMoved() {
        dismissCompletion();
        dismissHover();
        if (isAttached()) {
            refresh();
        }
        if (onCaretMove) {
            onCaretMove();
        }
    }

    void TextEditor::goToLine(
        const std::size_t line,
        const std::optional<std::size_t> utf16Column) {
        const auto row = std::min(line > 0 ? line - 1 : 0, lines.size() - 1);
        auto column = std::size_t{0};
        if (utf16Column) {
            try {
                column = LanguageClient::textOffset(lines[row], 0, *utf16Column);
            } catch (const std::runtime_error &) {
                column = 0;
            }
        }
        restorePosition({row, column});
    }

    void TextEditor::restorePosition(const Position &position) {
        setCaret(position);
        centerCaretVertically();
    }
    void TextEditor::centerCaretVertically() {
        const auto rows = visibleLines();
        centerCaretPending = !vScroll || rows == 0;
        if (centerCaretPending) {
            return;
        }

        const auto halfPage = rows / 2;
        const auto first = caret.line - std::min(caret.line, halfPage);
        vScroll->setValue(static_cast<float>(first));
    }

    std::string TextEditor::getSelectedText() const {
        if (!hasSelection()) {
            return {};
        }
        const auto start = getSelectionStart();
        const auto end = getSelectionEnd();
        if (start.line == end.line) {
            return lines[start.line].substr(start.column, end.column - start.column);
        }
        auto text = lines[start.line].substr(start.column);
        for (auto index = start.line + 1; index < end.line; index++) {
            text += '\n' + lines[index];
        }
        text += '\n' + lines[end.line].substr(0, end.column);
        return text;
    }

    void TextEditor::selectAll() {
        anchor = {};
        caret = endPosition();
        goalColumn = columnOf(lines[caret.line], caret.column);
        ensureCaretVisible();
        caretMoved();
    }

    void TextEditor::selectWordAt(const Position &position) {
        const auto at = clampPosition(position);
        const auto &line = lines[at.line];
        auto index = at.column;
        if (((index >= line.size()) || !isWordChar(line[index])) && (index > 0) && isWordChar(line[index - 1])) {
            index--;
        }
        if (index >= line.size()) {
            setCaret(at, false);
            return;
        }
        bool (*belongs)(char) = isSymbolChar;
        if (isWordChar(line[index])) {
            belongs = isWordChar;
        } else if (isSpaceChar(line[index])) {
            belongs = isSpaceChar;
        }
        auto start = index;
        auto end = index;
        while ((start > 0) && belongs(line[start - 1])) {
            start--;
        }
        while ((end < line.size()) && belongs(line[end])) {
            end = nextChar(line, end);
        }
        anchor = {at.line, start};
        caret = {at.line, end};
        goalColumn = columnOf(line, end);
        ensureCaretVisible();
        caretMoved();
    }

    void TextEditor::selectLine(const std::size_t line) {
        const auto index = std::min(line, lines.size() - 1);
        anchor = {index, 0};
        caret = (index + 1) < lines.size() ? Position{index + 1, 0} : Position{index, lines[index].size()};
        goalColumn = columnOf(lines[caret.line], caret.column);
        ensureCaretVisible();
        caretMoved();
    }

    void TextEditor::clearSelection() {
        if (!hasSelection()) {
            return;
        }
        anchor = caret;
        caretMoved();
    }

    void TextEditor::ensureCaretVisible() const {
        if ((vScroll == nullptr) || (hScroll == nullptr)) {
            return;
        }
        const auto caretRow = caret.line;
        const auto rows = visibleLines();
        if (rows > 0) {
            auto first = firstLine();
            if (caretRow < first) {
                first = caretRow;
            } else if (caretRow >= (first + rows)) {
                first = caretRow - rows + 1;
            }
            vScroll->setValue(static_cast<float>(first));
        }
        const auto columns = visibleColumns();
        if (columns > 0) {
            const auto column = columnOf(lines[caret.line], caret.column);
            auto first = firstColumn();
            if (column < first) {
                first = column;
            } else if (column >= (first + columns)) {
                first = column - columns + 1;
            }
            hScroll->setValue(static_cast<float>(first));
        }
    }

    void TextEditor::scrollCaretToTop() const {
        if (vScroll == nullptr) {
            return;
        }
        vScroll->setValue(static_cast<float>(caret.line));
        ensureCaretVisible();
    }

    void TextEditor::scrollCaretToCenter() const {
        if (vScroll == nullptr) {
            return;
        }
        const auto rows = visibleLines();
        if (rows == 0) {
            return;
        }
        const auto row = caret.line;
        const auto first = row > (rows / 2) ? row - rows / 2 : 0;
        vScroll->setValue(static_cast<float>(first));
        ensureCaretVisible();
    }

    void TextEditor::notifyUndoAvailability(const bool wasAvailable) const {
        if (onUndoAvailabilityChange && canUndo() != wasAvailable) {
            onUndoAvailabilityChange();
        }
    }

    void TextEditor::pushUndo(const EditKind kind) {
        redoStack.clear();
        if ((kind != EditKind::OTHER) && (kind == lastEdit) && (caret == lastEditCaret)) {
            return;
        }
        const auto couldUndo = canUndo();
        undoStack.push_back({lines, caret, anchor});
        if (undoStack.size() > MAX_UNDO) {
            undoStack.erase(undoStack.begin());
        }
        lastEdit = kind;
        notifyUndoAvailability(couldUndo);
    }

    void TextEditor::applyHistory(
        std::vector<UndoEntry> &from,
        std::vector<UndoEntry> &to) {
        if (readOnly || from.empty()) {
            return;
        }
        const auto couldUndo = canUndo();
        to.push_back({lines, caret, anchor});
        const auto &entry = from.back();
        lines = entry.lines;
        dismissCompletion();
        dismissHover();
        diagnostics.clear();
        ++textRevision;
        caret = clampPosition(entry.caret);
        anchor = clampPosition(entry.anchor);
        from.pop_back();
        notifyUndoAvailability(couldUndo);
        rebuildHighlighting();
        recomputeLongestLine();
        modified = true;
        lastEdit = EditKind::NONE;
        if (isAttached()) {
            updateMetrics();
            updateScrollBars();
        }
        ensureCaretVisible();
        if (isAttached()) {
            refresh();
        }
        if (onTextChange) {
            onTextChange();
        }
        if (onCaretMove) {
            onCaretMove();
        }
    }

    void TextEditor::undo() { applyHistory(undoStack, redoStack); }

    void TextEditor::redo() { applyHistory(redoStack, undoStack); }

    TextEditor::Position TextEditor::insertAt(
        const Position &at,
        const std::string &text) {
        const auto position = clampPosition(at);
        const auto parts = splitLines(text);
        auto &line = lines[position.line];
        const auto tail = line.substr(position.column);
        line.erase(position.column);
        line += parts.front();
        if (parts.size() == 1) {
            const auto end = Position{position.line, line.size()};
            line += tail;
            textChanged(position.line, 1);
            return end;
        }
        lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(position.line) + 1, parts.begin() + 1, parts.end());
        linesInfo.insert(
            linesInfo.begin() + static_cast<std::ptrdiff_t>(position.line) + 1,
            parts.size() - 1,
            LineInfo{});
        const auto last = position.line + parts.size() - 1;
        const auto end = Position{last, lines[last].size()};
        lines[last] += tail;
        textChanged(position.line, parts.size());
        return end;
    }

    void TextEditor::deleteRange(
        const Position &from,
        const Position &to) {
        const auto start = clampPosition(std::min(from, to));
        const auto end = clampPosition(std::max(from, to));
        if (start.line == end.line) {
            lines[start.line].erase(start.column, end.column - start.column);
        } else {
            lines[start.line] = lines[start.line].substr(0, start.column) + lines[end.line].substr(end.column);
            lines.erase(
                lines.begin() + static_cast<std::ptrdiff_t>(start.line) + 1,
                lines.begin() + static_cast<std::ptrdiff_t>(end.line) + 1);
            linesInfo.erase(
                linesInfo.begin() + static_cast<std::ptrdiff_t>(start.line) + 1,
                linesInfo.begin() + static_cast<std::ptrdiff_t>(end.line) + 1);
        }
        caret = start;
        anchor = start;
        textChanged(start.line, 1);
    }

    void TextEditor::insertText(const std::string &text) {
        if (readOnly || text.empty()) {
            return;
        }
        const auto typing = (text.size() == 1) && (text.front() != '\n');
        pushUndo(typing ? EditKind::TYPING : EditKind::OTHER);
        if (hasSelection()) {
            deleteRange(getSelectionStart(), getSelectionEnd());
        }
        if (indentation != nullptr) {
            auto &line = lines[caret.line];
            auto candidate = line;
            candidate.insert(caret.column, text);
            if (!indentation->shouldOutdent(line) && indentation->shouldOutdent(candidate)) {
                const auto indentSize = indentation->getLanguage() == "Dart" ? std::size_t{2} : tabSize;
                const auto count = leadingIndentSize(std::string_view{line}.substr(0, caret.column), indentSize);
                line.erase(0, count);
                caret.column -= count;
                anchor = caret;
            }
        }
        caret = insertAt(caret, text);
        anchor = caret;
        goalColumn = columnOf(lines[caret.line], caret.column);
        lastEditCaret = caret;
        ensureCaretVisible();
        caretMoved();
    }

    void TextEditor::deleteCurrentLine() {
        if (readOnly) {
            return;
        }
        const auto start = Position{caret.line, 0};
        const auto end = caret.line + 1 < lines.size() ? Position{caret.line + 1, 0} : endPosition();
        getNativeWindow().setClipboardText(lines[caret.line] + '\n');
        if (start != end) {
            pushUndo(EditKind::OTHER);
            deleteRange(start, end);
            goalColumn = 0;
            ensureCaretVisible();
            caretMoved();
        }
    }

    void TextEditor::deleteSelection() {
        if (readOnly || !hasSelection()) {
            return;
        }
        pushUndo(EditKind::OTHER);
        deleteRange(getSelectionStart(), getSelectionEnd());
        goalColumn = columnOf(lines[caret.line], caret.column);
        lastEditCaret = caret;
        ensureCaretVisible();
        caretMoved();
    }

    std::pair<
        std::size_t,
        std::size_t>
    TextEditor::selectedLines() const {
        const auto start = getSelectionStart();
        const auto end = getSelectionEnd();

        const auto last = end.line > start.line && end.column == 0 ? end.line - 1 : end.line;
        return {start.line, last};
    }

    void TextEditor::duplicateLines(const bool currentLineOnly) {
        if (readOnly) {
            return;
        }
        const auto [first, last] = currentLineOnly ? std::pair{caret.line, caret.line} : selectedLines();
        const auto count = last - first + 1;
        const auto copies = std::vector<std::string>{
            lines.begin() + static_cast<std::ptrdiff_t>(first),
            lines.begin() + static_cast<std::ptrdiff_t>(last + 1)};
        pushUndo(EditKind::OTHER);
        lines.insert(lines.begin() + static_cast<std::ptrdiff_t>(last + 1), copies.begin(), copies.end());
        linesInfo.insert(linesInfo.begin() + static_cast<std::ptrdiff_t>(last + 1), count, LineInfo{});
        caret.line += count;
        anchor.line += count;
        if (caret.line >= lines.size()) {
            caret = endPosition();
        }
        if (currentLineOnly) {
            anchor = caret;
        } else if (anchor.line >= lines.size()) {
            anchor = endPosition();
        }
        textChanged(first, count * 2);
        goalColumn = columnOf(lines[caret.line], caret.column);
        lastEditCaret = caret;
        ensureCaretVisible();
        caretMoved();
    }

    void TextEditor::moveLines(const bool down) {
        if (readOnly) {
            return;
        }
        const auto [first, last] = selectedLines();
        if (down ? last + 1 >= lines.size() : first == 0) {
            return;
        }
        pushUndo(EditKind::OTHER);
        const auto begin = lines.begin();
        if (down) {
            std::rotate(
                begin + static_cast<std::ptrdiff_t>(first),
                begin + static_cast<std::ptrdiff_t>(last + 1),
                begin + static_cast<std::ptrdiff_t>(last + 2));
            caret.line++;
            anchor.line++;
            if (caret.line >= lines.size()) {
                caret = endPosition();
            }
            if (anchor.line >= lines.size()) {
                anchor = endPosition();
            }
        } else {
            std::rotate(
                begin + static_cast<std::ptrdiff_t>(first - 1),
                begin + static_cast<std::ptrdiff_t>(first),
                begin + static_cast<std::ptrdiff_t>(last + 1));
            caret.line--;
            anchor.line--;
        }
        textChanged(down ? first : first - 1, last - first + 2);
        goalColumn = columnOf(lines[caret.line], caret.column);
        lastEditCaret = caret;
        ensureCaretVisible();
        caretMoved();
    }

    void TextEditor::insertLineAbove() {
        if (readOnly) {
            return;
        }
        const auto line = caret.line;
        const auto indentEnd = lines[line].find_first_not_of(" \t");
        const auto indent = lines[line].substr(0, indentEnd);
        pushUndo(EditKind::OTHER);
        insertAt({line, 0}, indent + '\n');
        caret = {line, indent.size()};
        anchor = caret;
        goalColumn = columnOf(lines[caret.line], caret.column);
        lastEditCaret = caret;
        ensureCaretVisible();
        caretMoved();
    }

    void TextEditor::insertNewLine() {
        if (readOnly) {
            return;
        }
        pushUndo(EditKind::OTHER);
        if (hasSelection()) {
            deleteRange(getSelectionStart(), getSelectionEnd());
        }
        const auto lineIndex = caret.line;
        const auto column = caret.column;
        const auto &line = lines[lineIndex];
        auto indent = std::string{};
        for (const auto c : line) {
            if ((c != ' ') && (c != '\t')) {
                break;
            }
            indent += c;
        }
        if (indent.size() > column) {
            indent.resize(column);
        }

        auto insertion = '\n' + indent;
        auto indentedCaret = std::optional<Position>{};
        if (indentation != nullptr) {
            auto code = line.substr(0, column);
            for (const auto &token : linesInfo[lineIndex].tokens) {
                if ((token.type != TokenType::COMMENT) && (token.type != TokenType::STRING) &&
                    (token.type != TokenType::ERROR)) {
                    continue;
                }
                const auto start = std::min(token.start, code.size());
                const auto end = std::min(token.start + token.length, code.size());
                std::fill(
                    code.begin() + static_cast<std::ptrdiff_t>(start),
                    code.begin() + static_cast<std::ptrdiff_t>(end),
                    ' ');
                if ((start < end) && (token.type != TokenType::COMMENT)) {
                    code[start] = 'x';
                }
            }
            if (indentation->shouldIndentAfter(code)) {
                const auto &language = indentation->getLanguage();
                const auto useSpaces = language == "Dart" || language == "YAML" ||
                                       (insertSpaces && language != "Go" && language != "Go Mod");
                const auto indentSize = language == "Dart" ? std::size_t{2} : tabSize;
                const auto unit = useSpaces ? std::string(indentSize, ' ') : std::string{"\t"};
                insertion += unit;
                if (indentation->shouldOutdent(std::string_view{line}.substr(column))) {
                    indentedCaret = Position{lineIndex + 1, indent.size() + unit.size()};
                    insertion += '\n' + indent;
                }
            }
        }
        caret = insertAt(caret, insertion);
        if (indentedCaret.has_value()) {
            caret = *indentedCaret;
        }
        anchor = caret;
        goalColumn = columnOf(lines[caret.line], caret.column);
        lastEditCaret = caret;
        ensureCaretVisible();
        caretMoved();
    }

    void TextEditor::deleteBefore(const bool word) {
        if (readOnly) {
            return;
        }
        if (hasSelection()) {
            deleteSelection();
            return;
        }
        if ((caret.line == 0) && (caret.column == 0)) {
            return;
        }
        pushUndo(word ? EditKind::OTHER : EditKind::DELETING);
        if (word) {
            deleteRange(wordBoundary(caret, false), caret);
        } else if (caret.column > 0) {
            auto from = previousChar(lines[caret.line], caret.column);
            const auto indent = lines[caret.line].substr(0, caret.column);
            if (insertSpaces && (indent.find_first_not_of(' ') == std::string::npos) && (caret.column % tabSize == 0)) {
                from = caret.column - tabSize;
            }
            deleteRange({caret.line, from}, caret);
        } else {
            deleteRange({caret.line - 1, lines[caret.line - 1].size()}, caret);
        }
        goalColumn = columnOf(lines[caret.line], caret.column);
        lastEditCaret = caret;
        ensureCaretVisible();
        caretMoved();
    }

    void TextEditor::deleteAfter(const bool word) {
        if (readOnly) {
            return;
        }
        if (hasSelection()) {
            deleteSelection();
            return;
        }
        const auto &line = lines[caret.line];
        if ((caret.column >= line.size()) && ((caret.line + 1) >= lines.size())) {
            return;
        }
        pushUndo(word ? EditKind::OTHER : EditKind::DELETING);
        if (word) {
            deleteRange(caret, wordBoundary(caret, true));
        } else if (caret.column < line.size()) {
            deleteRange(caret, {caret.line, nextChar(line, caret.column)});
        } else {
            deleteRange(caret, {caret.line + 1, 0});
        }
        lastEditCaret = caret;
        ensureCaretVisible();
        caretMoved();
    }

    void TextEditor::indentSelection(const bool unindent) {
        if (readOnly) {
            return;
        }
        pushUndo(EditKind::OTHER);
        const auto tab = insertSpaces ? std::string(tabSize, ' ') : std::string{"\t"};
        const auto first = getSelectionStart().line;
        const auto last = getSelectionEnd().line;
        for (auto index = first; index <= last; index++) {
            auto &line = lines[index];
            if (unindent) {
                if (line.starts_with('\t')) {
                    line.erase(0, 1);
                } else {
                    auto spaces = std::size_t{0};
                    while ((spaces < tabSize) && (spaces < line.size()) && (line[spaces] == ' ')) {
                        spaces++;
                    }
                    line.erase(0, spaces);
                }
            } else if (!line.empty()) {
                line.insert(0, tab);
            }
        }
        caret = clampPosition(caret);
        anchor = clampPosition(anchor);
        textChanged(first, last - first + 1);
        lastEditCaret = caret;
        caretMoved();
    }

    void TextEditor::toggleComment() {
        if (readOnly || (highlighter == nullptr)) {
            return;
        }
        if (const auto &prefix = highlighter->getLineComment(); !prefix.empty()) {
            toggleLineComment(prefix);
            return;
        }
        if (const auto &block = highlighter->getBlockComment(); !block.open.empty() && !block.close.empty()) {
            toggleBlockComment(block.open, block.close);
        }
    }

    void TextEditor::toggleLineComment(const std::string &prefix) {
        pushUndo(EditKind::OTHER);
        const auto first = getSelectionStart().line;
        const auto last = getSelectionEnd().line;
        auto commented = true;
        for (auto index = first; (index <= last) && commented; index++) {
            const auto &line = lines[index];
            const auto start = line.find_first_not_of(" \t");
            if (start == std::string::npos) {
                continue;
            }
            commented = line.compare(start, prefix.size(), prefix) == 0;
        }
        for (auto index = first; index <= last; index++) {
            auto &line = lines[index];
            const auto start = line.find_first_not_of(" \t");
            if (start == std::string::npos) {
                continue;
            }
            if (commented) {
                line.erase(start, prefix.size());
            } else {
                line.insert(start, prefix);
            }
        }
        caret = clampPosition(caret);
        anchor = clampPosition(anchor);
        textChanged(first, last - first + 1);
        lastEditCaret = caret;
        caretMoved();
    }

    void TextEditor::toggleBlockComment(
        const std::string &open,
        const std::string &close) {
        const auto first = getSelectionStart().line;
        const auto last = getSelectionEnd().line;

        auto firstContent = first;
        while ((firstContent <= last) && (lines[firstContent].find_first_not_of(" \t") == std::string::npos)) {
            firstContent++;
        }
        if (firstContent > last) {
            return;
        }
        auto lastContent = last;
        while ((lastContent > firstContent) && (lines[lastContent].find_first_not_of(" \t") == std::string::npos)) {
            lastContent--;
        }

        auto &firstLine = lines[firstContent];
        auto &lastLine = lines[lastContent];
        const auto startPos = firstLine.find_first_not_of(" \t");
        const auto endPos = lastLine.find_last_not_of(" \t");

        const auto commented = (firstLine.compare(startPos, open.size(), open) == 0) && (endPos != std::string::npos) &&
                               ((endPos + 1) >= close.size()) &&
                               (lastLine.compare(endPos + 1 - close.size(), close.size(), close) == 0) &&
                               !((firstContent == lastContent) &&
                                 ((startPos + open.size()) > (endPos + 1 - close.size())));

        pushUndo(EditKind::OTHER);
        if (commented) {
            lastLine.erase(endPos + 1 - close.size(), close.size());
            firstLine.erase(startPos, open.size());
        } else {
            lastLine.insert(endPos + 1, close);
            firstLine.insert(startPos, open);
        }
        caret = clampPosition(caret);
        anchor = clampPosition(anchor);
        textChanged(firstContent, lastContent - firstContent + 1);
        lastEditCaret = caret;
        caretMoved();
    }

    void TextEditor::copyToClipboard() const {
        if (!hasSelection()) {
            getNativeWindow().setClipboardText(lines[caret.line] + '\n');
            return;
        }
        auto text = getSelectedText();
        const auto start = getSelectionStart();
        const auto end = getSelectionEnd();
        if ((start.column == 0) && (end.column == lines[end.line].size()) && ((end.line + 1) < lines.size())) {
            text += '\n';
        }
        getNativeWindow().setClipboardText(std::move(text));
    }

    void TextEditor::cutToClipboard() {
        if (readOnly || !hasSelection()) {
            return;
        }
        getNativeWindow().setClipboardText(getSelectedText());
        deleteSelection();
    }

    void TextEditor::pasteFromClipboard() {
        if (readOnly) {
            return;
        }
        getNativeWindow().requestClipboardText([target = weak_from_this()](std::string text) {
            const auto editor = std::static_pointer_cast<TextEditor>(target.lock());
            if (editor && editor->isFocused() && !editor->readOnly) {
                editor->insertText(text);
            }
        });
    }

    void TextEditor::dismissCompletion() {
        ++completionGeneration;
        completionRequested = false;
        if (const auto timer = std::exchange(completionTimer, {})) {
            timer->stop();
        }
        if (const auto popup = std::exchange(completionPopup, {})) {
            remove(popup);
        }
    }

    void TextEditor::requestCompletion(const bool immediate) {
        dismissCompletion();
        dismissHover();
        if (!onCompletionRequest || readOnly || hasSelection() || !isFocused()) {
            return;
        }
        completionRequested = true;
        dismissDefinitionHover();
        if (immediate) {
            onCompletionRequest(completionGeneration, caret);
            return;
        }
        completionTimer = etabli::ctx().timers.create(
            0.18f,
            [target = weak_from_this(), generation = completionGeneration] {
                const auto editor = std::static_pointer_cast<TextEditor>(target.lock());
                if (editor && editor->completionGeneration == generation && editor->isVisible() &&
                    editor->isFocused() && editor->onCompletionRequest) {
                    editor->completionTimer.reset();
                    editor->onCompletionRequest(generation, editor->caret);
                }
            });
    }

    void TextEditor::showCompletion(
        const std::size_t generation,
        const std::vector<CompletionItem> &items) {
        if (generation != completionGeneration) {
            return;
        }
        if (items.empty()) {
            dismissCompletion();
            return;
        }
        if (!isVisible() || !isFocused() || hasSelection() || readOnly || lineHeight <= 0.0f ||
            codeRect.width <= 0.0f) {
            return;
        }
        const auto first = firstLine();
        const auto column = columnOf(lines[caret.line], caret.column);
        const auto left = firstColumn();
        if (caret.line < first || caret.line >= first + visibleLines() || column < left ||
            column > left + visibleColumns()) {
            return;
        }

        const auto x = codeRect.x + static_cast<float>(column - left) * charWidth;
        const auto y = codeRect.y + codeRect.height - static_cast<float>(caret.line - first + 1) * lineHeight;
        const auto width = std::min(codeRect.width, charWidth * 56.0f);
        completionPopup = addPopup(std::make_shared<CompletionPopup>(x, y));
        completionPopup->showItems(width, lineHeight, getFontScale(), items);
    }

    void TextEditor::acceptCompletion() {
        auto selected = !readOnly && !hasSelection() ? completionPopup->takeSelectedItem() : std::nullopt;
        dismissCompletion();
        if (!selected) {
            return;
        }
        auto &item = *selected;

        struct Edit {
            std::size_t start, end;
            std::string text;
            bool primary;
        };
        auto text = getText();
        auto edits = std::vector<Edit>{};
        const auto appendEdit = [&](const CompletionTextEdit &edit, const bool primary) {
            const auto &range = edit.range;
            edits.push_back(
                {LanguageClient::textOffset(text, range.startLine, range.startColumn),
                 LanguageClient::textOffset(text, range.endLine, range.endColumn),
                 edit.newText,
                 primary});
        };
        try {
            if (item.textEdit) {
                appendEdit(*item.textEdit, true);
            } else {
                const auto &line = lines[caret.line];
                auto start = caret.column;
                while (start > 0 && isWordChar(line[start - 1])) {
                    --start;
                }
                const auto offset = LanguageClient::textOffset(text, caret.line, 0);
                edits.push_back({offset + start, offset + caret.column, std::move(item.insertText), true});
            }
            for (const auto &edit : item.additionalTextEdits) {
                appendEdit(edit, false);
            }
        } catch (const std::runtime_error &) {
            return;
        }

        std::ranges::sort(edits, std::greater{}, &Edit::start);
        auto limit = text.size();
        auto cursor = std::optional<std::size_t>{};
        for (std::size_t index = 0; index < edits.size(); ++index) {
            auto &edit = edits[index];
            if (edit.start > edit.end || edit.end > limit || (index > 0 && edit.start == edits[index - 1].start)) {
                return;
            }
            std::erase(edit.text, '\r');
            text.replace(edit.start, edit.end - edit.start, edit.text);
            if (edit.primary) {
                cursor = edit.start + edit.text.size();
            } else if (cursor) {
                *cursor = *cursor - (edit.end - edit.start) + edit.text.size();
            }
            limit = edit.start;
        }

        const auto prefix = std::string_view{text}.substr(0, *cursor);
        const auto newline = prefix.rfind('\n');
        const auto position = Position{
            static_cast<std::size_t>(std::ranges::count(prefix, '\n')),
            newline == std::string_view::npos ? prefix.size() : prefix.size() - newline - 1};
        replaceText(text);
        setCaret(position, false, false);
    }

    bool TextEditor::onTextInput(const std::string &text) {
        if (readOnly || getNativeWindow().getInputModifiers().ctrl) {
            return false;
        }
        auto handled = false;
        if (text.size() == 1) {
            const auto character = text.front();
            const auto quote = character == '"' || character == '\'';
            const auto &line = lines[caret.line];
            auto backslashes = std::size_t{0};
            for (auto column = caret.column; column > 0 && line[column - 1] == '\\'; column--) {
                backslashes++;
            }
            const auto escaped = quote && backslashes % 2 != 0;
            const auto closing = character == ')' || character == ']' || character == '}' || quote;
            if (!hasSelection() && closing && !escaped && caret.column < line.size() &&
                line[caret.column] == character) {
                setCaret({caret.line, caret.column + 1}, false, false);
                lastEdit = EditKind::NONE;
                handled = true;
            } else {
                auto partner = char{};
                switch (character) {
                case '(':
                    partner = ')';
                    break;
                case '[':
                    partner = ']';
                    break;
                case '{':
                    partner = '}';
                    break;
                case '"':
                case '\'':
                    partner = character;
                    break;
                default:
                    break;
                }
                const auto pairQuote = !escaped && (caret.column == 0 || !isWordChar(line[caret.column - 1])) &&
                                       (caret.column == line.size() || !isWordChar(line[caret.column]));
                if (partner != char{} && (!quote || hasSelection() || pairQuote)) {
                    const auto selected = hasSelection();
                    const auto start = getSelectionStart();
                    const auto content = getSelectedText();
                    insertText(std::string(1, character) + content + partner);
                    const auto end = Position{caret.line, caret.column - 1};
                    setCaret({start.line, start.column + 1}, false, false);
                    if (selected) {
                        setCaret(end, true, false);
                    }
                    lastEdit = EditKind::NONE;
                    handled = true;
                }
            }
        }
        if (!handled) {
            insertText(text);
        }
        if (!text.empty()) {
            const auto character = text.back();
            const auto prefix = std::string_view{lines[caret.line]}.substr(0, caret.column);
            if (isWordChar(character) || character == '.' || prefix.ends_with("->") || prefix.ends_with("::")) {
                requestCompletion(false);
            } else if (onLanguageAction && (character == '(' || character == ',')) {
                onLanguageAction(LanguageAction::SIGNATURE, caret);
            }
        }
        return true;
    }

    void TextEditor::setSearchRanges(std::vector<SearchRange> ranges) {
        searchRanges = std::move(ranges);
        if (isAttached()) {
            refresh();
        }
    }

    bool TextEditor::onKeyDown(const KeyCode key) {
        if (updateDefinitionControl(key, true)) {
            return false;
        }
        dismissHover();
        const auto modifiers = getNativeWindow().getInputModifiers();
        if (readOnly && (key == KeyCode::enter || key == KeyCode::keypadEnter || key == KeyCode::tab ||
                         key == KeyCode::backspace || key == KeyCode::deleteKey)) {
            return false;
        }
        return !modifiers.ctrl && !modifiers.alt && key != KeyCode::escape;
    }

    bool TextEditor::onShortcutKey(
        const Key &key,
        const Widget &) {
        Key original{};
        const auto command = Keymap::match(ShortcutContext::SOURCE, key, &original);
        if (command == ShortcutCommand::NONE) {
            return false;
        }
        const auto ctrl = original.modifiers.ctrl;
        const auto shift = original.modifiers.shift;
        if (command == ShortcutCommand::COMPLETE && onCompletionRequest) {
            requestCompletion(true);
            return true;
        }
        if (command == ShortcutCommand::DISMISS && (completionRequested || hoverTooltip)) {
            dismissCompletion();
            dismissHover();
            return true;
        }
        if (completionPopup && !ctrl && !shift && !original.modifiers.alt) {
            if (command == ShortcutCommand::UP || command == ShortcutCommand::DOWN) {
                completionPopup->moveSelection(command == ShortcutCommand::UP ? -1 : 1);
                return true;
            }
            if (command == ShortcutCommand::ENTER || command == ShortcutCommand::TAB) {
                acceptCompletion();
                return true;
            }
        }
        dismissHover();
        if (onLanguageAction) {
            auto languageAction = std::optional<LanguageAction>{};
            switch (command) {
            case ShortcutCommand::DEFINITION:
                languageAction = LanguageAction::DEFINITION;
                break;
            case ShortcutCommand::REFERENCES:
                languageAction = LanguageAction::REFERENCES;
                break;
            case ShortcutCommand::RENAME:
                languageAction = LanguageAction::RENAME;
                break;
            case ShortcutCommand::FORMAT:
                languageAction = LanguageAction::FORMAT;
                break;
            case ShortcutCommand::DOCUMENT_SYMBOLS:
                languageAction = LanguageAction::DOCUMENT_SYMBOLS;
                break;
            case ShortcutCommand::WORKSPACE_SYMBOLS:
                languageAction = LanguageAction::WORKSPACE_SYMBOLS;
                break;
            case ShortcutCommand::SIGNATURE:
                languageAction = LanguageAction::SIGNATURE;
                break;
            default:
                break;
            }
            if (languageAction) {
                dismissCompletion();
                onLanguageAction(*languageAction, caret);
                return true;
            }
        }
        switch (command) {
        case ShortcutCommand::SELECT_ALL:
            selectAll();
            return true;
        case ShortcutCommand::COPY:
            copyToClipboard();
            return true;
        case ShortcutCommand::CUT:
            if (hasSelection()) {
                cutToClipboard();
            } else {
                deleteCurrentLine();
            }
            return true;
        case ShortcutCommand::PASTE:
            pasteFromClipboard();
            return true;
        case ShortcutCommand::REDO:
            redo();
            return true;
        case ShortcutCommand::DUPLICATE_DOWN:
        case ShortcutCommand::DUPLICATE_UP:
            if (readOnly) {
                return false;
            }
            duplicateLines(command == ShortcutCommand::DUPLICATE_DOWN);
            return true;
        case ShortcutCommand::MOVE_UP:
        case ShortcutCommand::MOVE_DOWN:
            if (readOnly) {
                return false;
            }
            moveLines(command == ShortcutCommand::MOVE_DOWN);
            return true;
        case ShortcutCommand::INSERT_LINE_ABOVE:
            if (readOnly) {
                return false;
            }
            insertLineAbove();
            return true;
        case ShortcutCommand::TOGGLE_COMMENT:
            toggleComment();
            return true;
        case ShortcutCommand::LEFT:
            if (ctrl) {
                setCaret(wordBoundary(caret, false), shift, false);
            } else if (!shift && hasSelection()) {
                setCaret(getSelectionStart(), false, false);
            } else if (caret.column > 0) {
                setCaret({caret.line, previousChar(lines[caret.line], caret.column)}, shift, false);
            } else if (caret.line > 0) {
                setCaret({caret.line - 1, lines[caret.line - 1].size()}, shift, false);
            }
            return true;
        case ShortcutCommand::RIGHT:
            if (ctrl) {
                setCaret(wordBoundary(caret, true), shift, false);
            } else if (!shift && hasSelection()) {
                setCaret(getSelectionEnd(), false, false);
            } else if (caret.column < lines[caret.line].size()) {
                setCaret({caret.line, nextChar(lines[caret.line], caret.column)}, shift, false);
            } else if ((caret.line + 1) < lines.size()) {
                setCaret({caret.line + 1, 0}, shift, false);
            }
            return true;
        case ShortcutCommand::UP:
            if (ctrl) {
                vScroll->setValue(vScroll->getValue() - 1.0f);
            } else if (caret.line > 0) {
                const auto line = caret.line - 1;
                moveCaret({line, indexOf(lines[line], goalColumn)}, shift);
            } else {
                setCaret({0, 0}, shift, false);
            }
            return true;
        case ShortcutCommand::DOWN:
            if (ctrl) {
                vScroll->setValue(vScroll->getValue() + 1.0f);
            } else if ((caret.line + 1) < lines.size()) {
                const auto line = caret.line + 1;
                moveCaret({line, indexOf(lines[line], goalColumn)}, shift);
            } else {
                setCaret({caret.line, lines[caret.line].size()}, shift, false);
            }
            return true;
        case ShortcutCommand::PAGE_UP: {
            const auto page = std::max(std::size_t{1}, visibleLines());
            const auto row = caret.line;
            const auto line = documentLine(row > page ? row - page : 0);
            moveCaret({line, indexOf(lines[line], goalColumn)}, shift);
            return true;
        }
        case ShortcutCommand::PAGE_DOWN: {
            const auto page = std::max(std::size_t{1}, visibleLines());
            const auto line = documentLine(caret.line + page);
            moveCaret({line, indexOf(lines[line], goalColumn)}, shift);
            return true;
        }
        case ShortcutCommand::HOME: {
            if (ctrl) {
                setCaret({0, 0}, shift, true);
                return true;
            }
            const auto &line = lines[caret.line];
            const auto indent = line.find_first_not_of(" \t");
            const auto start = indent == std::string::npos ? std::size_t{0} : indent;
            setCaret({caret.line, caret.column == start ? std::size_t{0} : start}, shift, false);
            return true;
        }
        case ShortcutCommand::END:
            setCaret(ctrl ? endPosition() : Position{caret.line, lines[caret.line].size()}, shift, ctrl);
            return true;
        case ShortcutCommand::ENTER:
            if (readOnly) {
                return false;
            }
            insertNewLine();
            return true;
        case ShortcutCommand::TAB:
            if (readOnly) {
                return false;
            }
            if (shift || (getSelectionStart().line != getSelectionEnd().line)) {
                indentSelection(shift);
            } else {
                insertText(
                    insertSpaces ? std::string(tabSize - (columnOf(lines[caret.line], caret.column) % tabSize), ' ')
                                 : std::string{"\t"});
            }
            return true;
        case ShortcutCommand::BACKSPACE:
            if (readOnly) {
                return false;
            }
            deleteBefore(ctrl);
            return true;
        case ShortcutCommand::DELETE:
            if (readOnly) {
                return false;
            }
            deleteAfter(ctrl);
            return true;
        default:
            break;
        }
        return false;
    }

    bool TextEditor::onKeyUp(const KeyCode key) {
        updateDefinitionControl(key, false);
        return false;
    }

    bool TextEditor::scrollWithWheel(
        const etabli::MouseButton button,
        const float x,
        const float y,
        const float notches) const {
        if ((button != etabli::MouseButton::wheel) || (vScroll == nullptr)) {
            return false;
        }
        if (!isVisible() || !getRect().contains(x, y)) {
            return false;
        }
        vScroll->setValue(vScroll->getValue() + notches * WHEEL_LINES);
        return true;
    }

    bool TextEditor::onMouseDown(
        const etabli::MouseButton button,
        const float x,
        const float y) {
        if (scrollWithWheel(button, x, y, 1.0f)) {
            return true;
        }
        if (button == MouseButton::right && isEnabled() && isVisible() && textArea &&
            textArea->getRect().contains(x, y) && onLanguageAction) {
            dismissCompletion();
            dismissHover();
            showLanguageMenu(x, y);
            return true;
        }
        if ((button != etabli::MouseButton::left) || !isEnabled() || !isVisible()) {
            return false;
        }
        if ((textArea == nullptr) || !textArea->getRect().contains(x, y)) {
            return false;
        }
        const auto gutterLeft = codeRect.x - gutterWidth;
        if (onBreakpointToggle && lineHeight > 0.0f && x >= gutterLeft && x < gutterLeft + breakpointGutterWidth) {
            const auto row = static_cast<std::size_t>(std::max(0.0f, (codeRect.y + codeRect.height - y) / lineHeight));
            const auto line = firstLine() + row;
            if (line < lines.size()) {
                onBreakpointToggle(line + 1);
            }
            return true;
        }
        dismissCompletion();
        dismissHover();
        definitionPointer.reset();
        dismissDefinitionHover();
        if (onLanguageAction && getNativeWindow().getInputModifiers().ctrl) {
            if (const auto position = hoverPositionAt(x, y)) {
                onLanguageAction(LanguageAction::DEFINITION, *position);
                return true;
            }
        }
        const auto position = positionAt(x, y);
        switch (clickCountAt(position)) {
        case 2: {
            if (onLineDoubleClick && onLineDoubleClick(position.line)) {
                clickCount = 0;
                selecting = false;
                return true;
            }
            selectWordAt(position);
            return true;
        }
        case 3: {
            selectLine(position.line);
            return true;
        }
        default:
            break;
        }
        setCaret(position, getNativeWindow().getInputModifiers().shift);
        selecting = true;
        return true;
    }

    bool TextEditor::onMouseUp(
        const etabli::MouseButton button,
        const float x,
        const float y) {
        if (scrollWithWheel(button, x, y, -1.0f)) {
            return true;
        }
        if (button == etabli::MouseButton::left) {
            selecting = false;
        }
        return false;
    }

    std::uint32_t TextEditor::clickCountAt(const Position &position) {
        const auto now = std::chrono::steady_clock::now();
        const auto sameSpot = (position.line == lastClickPosition.line) &&
                              ((std::max(position.column, lastClickPosition.column) -
                                std::min(position.column, lastClickPosition.column)) <= 1);
        const auto chained = sameSpot && ((now - lastClickTime) <= MULTI_CLICK_DELAY);

        clickCount = (chained && (clickCount < 3)) ? clickCount + 1 : 1;
        lastClickPosition = position;
        lastClickTime = now;
        return clickCount;
    }

    std::optional<TextEditor::Position> TextEditor::hoverPositionAt(
        const float x,
        const float y) const {
        if (lineHeight <= 0.0f || charWidth <= 0.0f || !codeRect.contains(x, y)) {
            return std::nullopt;
        }

        const auto row = static_cast<std::size_t>((codeRect.y + codeRect.height - y) / lineHeight);
        const auto line = firstLine() + row;
        if (line >= lines.size()) {
            return std::nullopt;
        }

        const auto column = firstColumn() + static_cast<std::size_t>((x - codeRect.x) / charWidth);
        const auto &text = lines[line];
        const auto index = indexOf(text, column);
        if (index >= text.size() || text[index] == ' ' || text[index] == '\t' || columnOf(text, index) != column) {
            return std::nullopt;
        }
        return Position{line, index};
    }

    bool TextEditor::onMouseMove(
        const std::uint32_t buttonsState,
        const float x,
        const float y) {
        updateTextCursor(isEnabled() && codeRect.contains(x, y));
        definitionPointer = buttonsState == 0 ? std::optional{Point2D{x, y}} : std::nullopt;
        definitionControlHeld = getNativeWindow().getInputModifiers().ctrl;
        if (!definitionControlHeld) {
            definitionControlKeys = 0;
        }
        updateDefinitionHover();
        if (definitionControlHeld && definitionRange) {
            if (hoverPosition || hoverTooltip) {
                dismissHover();
            }
            return false;
        }
        if (buttonsState == 0 && !completionRequested && showGitMarkerHint(x, y)) {
            return false;
        }
        if (gitHoverLine) {
            dismissHover();
        }
        const auto position = buttonsState == 0 && !completionRequested && onHoverRequest ? hoverPositionAt(x, y)
                                                                                          : std::nullopt;
        if (position == hoverPosition) {
            return false;
        }
        dismissHover();
        if (position) {
            hoverPosition = position;
            hoverX = x;
            hoverY = y;
            hoverTimer = ctx().timers.create(0.5f, [target = weak_from_this(), generation = hoverGeneration] {
                const auto editor = std::static_pointer_cast<TextEditor>(target.lock());
                if (editor && editor->hoverGeneration == generation && editor->isVisible() && editor->onHoverRequest) {
                    editor->hoverTimer.reset();
                    editor->onHoverRequest(generation, *editor->hoverPosition);
                }
            });
        }
        return false;
    }

    bool TextEditor::showGitMarkerHint(
        const float x,
        const float y) {
        if (lineHeight <= 0.0f || gitMarkerRect.width <= 0.0f || !gitMarkerRect.contains(x, y)) {
            return false;
        }
        const auto row = static_cast<std::size_t>((gitMarkerRect.y + gitMarkerRect.height - y) / lineHeight);
        const auto line = firstLine() + row;
        if (line >= gitLineMarkers.size() || gitLineMarkers[line] == GitLineChange::NONE) {
            return false;
        }
        if (gitHoverLine == line) {
            return true;
        }
        dismissHover();
        gitHoverLine = line;
        const auto label = [this, line] {
            switch (gitLineMarkers[line]) {
            case GitLineChange::ADDED:
                return "source_git_added";
            case GitLineChange::MODIFIED:
                return "source_git_modified";
            case GitLineChange::DELETED:
                return "source_git_deleted";
            case GitLineChange::UNTRACKED:
                return "source_git_untracked";
            case GitLineChange::NONE:
                return "";
            }
            return "";
        }();
        hoverTooltip = addPopup(std::make_shared<ui::Tooltip>(_T(label), x, y));
        return true;
    }

    void TextEditor::showLanguageMenu(
        const float x,
        const float y) {
        const auto position = hoverPositionAt(x, y).value_or(caret);
        const auto &windowRect = getWindow().getRect();
        constexpr auto entries = std::array{
            std::pair{"source_definition", LanguageAction::DEFINITION},
            std::pair{"source_references", LanguageAction::REFERENCES},
            std::pair{"source_rename", LanguageAction::RENAME},
            std::pair{"source_format", LanguageAction::FORMAT},
            std::pair{"source_document_symbols", LanguageAction::DOCUMENT_SYMBOLS},
            std::pair{"source_workspace_symbols", LanguageAction::WORKSPACE_SYMBOLS}};
        const auto menu = std::make_shared<ui::PopupMenu>(
            Rect{windowRect.x + x, windowRect.y + y, 0.0f, 0.0f},
            [entries](ui::MenuBox &box) {
                for (const auto &[label, action] : entries) {
                    box.addItem(_T(label));
                }
            },
            [weak = weak_from_this(), position, revision = textRevision, entries](const int32 index) {
                if (const auto editor = std::static_pointer_cast<TextEditor>(weak.lock());
                    editor && editor->isVisible() && editor->onLanguageAction && revision == editor->textRevision &&
                    index >= 0 && static_cast<std::size_t>(index) < entries.size()) {
                    editor->onLanguageAction(entries[index].second, position);
                }
            });
        getNativeWindow().addUiWindow(menu);
    }

    void TextEditor::onHide() {
        updateTextCursor(false);
        definitionPointer.reset();
        definitionControlKeys = 0;
        definitionControlHeld = false;
        dismissDefinitionHover();
        dismissCompletion();
        dismissHover();
    }

    void TextEditor::updateTextCursor(const bool active) {
        if (textCursorActive == active) {
            return;
        }
        textCursorActive = active;
        if (isAttached()) {
            getNativeWindow().setMouseCursor(active ? MouseCursor::text : MouseCursor::arrow);
        }
    }

    void TextEditor::onMouseLeave() {
        updateTextCursor(false);
        definitionPointer.reset();
        dismissDefinitionHover();
        dismissHover();
    }

    void TextEditor::setOnDefinitionRequest(HoverRequest callback) {
        if (!callback && !onDefinitionRequest) {
            return;
        }
        dismissDefinitionHover();
        onDefinitionRequest = std::move(callback);
        updateDefinitionHover();
    }

    bool TextEditor::updateDefinitionControl(
        const KeyCode key,
        const bool pressed) {
        constexpr auto leftControl = static_cast<KeyCode>(29);
        constexpr auto rightControl = static_cast<KeyCode>(97);
        if (key != leftControl && key != rightControl) {
            return false;
        }
        const auto mask = key == leftControl ? 1u : 2u;
        if (pressed) {
            definitionControlKeys |= mask;
        } else {
            definitionControlKeys &= ~mask;
        }
        definitionControlHeld = definitionControlKeys != 0;
        updateDefinitionHover();
        return true;
    }

    void TextEditor::updateDefinitionHover() {
        if (!definitionPointer || !definitionControlHeld || !onDefinitionRequest || completionRequested ||
            !isAttached() || !isEnabled() || !isVisible()) {
            dismissDefinitionHover();
            return;
        }
        const auto position = hoverPositionAt(definitionPointer->x, definitionPointer->y);
        if (!position) {
            dismissDefinitionHover();
            return;
        }
        const auto range = definitionSymbolRange(*position);
        if (definitionRange == range) {
            return;
        }
        dismissDefinitionHover();
        dismissHover();
        definitionRange = range;
        onDefinitionRequest(definitionGeneration, *position);
    }

    std::pair<
        TextEditor::Position,
        TextEditor::Position>
    TextEditor::definitionSymbolRange(const Position position) const {
        const auto &line = lines[position.line];
        auto start = position.column;
        auto end = nextChar(line, start);
        const auto identifierByte = [](const char byte) {
            return isWordChar(byte) || static_cast<unsigned char>(byte) >= 0x80;
        };
        if (identifierByte(line[start])) {
            while (start > 0 && identifierByte(line[start - 1])) {
                --start;
            }
            while (end < line.size() && identifierByte(line[end])) {
                end = nextChar(line, end);
            }
        }
        return {{position.line, start}, {position.line, end}};
    }

    void TextEditor::showDefinitionHover(const std::size_t generation) {
        if (generation == definitionGeneration && definitionRange && definitionControlHeld && isAttached() &&
            isEnabled() && isVisible() && !completionRequested) {
            definitionResolved = true;
            refresh();
        }
    }

    void TextEditor::dismissDefinitionHover() {
        if (definitionRange) {
            ++definitionGeneration;
            definitionRange.reset();
        }
        if (std::exchange(definitionResolved, false) && isAttached()) {
            refresh();
        }
    }

    void TextEditor::dismissHover() {
        ++hoverGeneration;
        hoverPosition.reset();
        gitHoverLine.reset();
        if (auto timer = std::exchange(hoverTimer, {})) {
            timer->stop();
        }
        if (auto tooltip = std::exchange(hoverTooltip, {})) {
            remove(tooltip);
        }
    }

    void TextEditor::showHover(
        const std::size_t generation,
        const std::string &text) {
        if (generation != hoverGeneration || !isVisible() || !hoverPosition || text.empty() ||
            hoverPositionAt(hoverX, hoverY) != hoverPosition) {
            return;
        }
        if (hoverTooltip) {
            hoverTooltip->setText(text);
            return;
        }
        hoverTooltip = addPopup(std::make_shared<etabli::ui::Tooltip>(text, hoverX, hoverY - lineHeight));
    }

    void TextEditor::showSignature(const std::string &text) {
        dismissHover();
        if (!isFocused() || text.empty() || caret.line < firstLine() || lineHeight <= 0.0f) {
            return;
        }
        const auto row = caret.line - firstLine();
        const auto column = columnOf(lines[caret.line], caret.column);
        if (row >= visibleLines() || column < firstColumn() || column > firstColumn() + visibleColumns()) {
            return;
        }
        const auto x = codeRect.x + static_cast<float>(column - firstColumn()) * charWidth;
        const auto y = codeRect.y + codeRect.height - static_cast<float>(row + 1) * lineHeight;
        hoverTooltip = addPopup(std::make_shared<ui::Tooltip>(text, x, y));
    }

    void TextEditor::setDiagnostics(std::vector<Diagnostic> items) {
        if (diagnostics != items) {
            diagnostics = std::move(items);
            if (isAttached()) {
                refresh();
            }
        }
    }

    bool TextEditor::eventMouseMove(
        const std::uint32_t buttonsState,
        const float x,
        const float y) {
        if (selecting) {
            if (buttonsState & static_cast<std::uint32_t>(etabli::MouseButton::left)) {
                setCaret(positionAt(x, y), true);
                return true;
            }
            selecting = false;
        }
        if (!codeRect.contains(x, y)) {
            updateTextCursor(false);
        }
        return Widget::eventMouseMove(buttonsState, x, y);
    }

    void TextEditor::draw(
        UIResource &,
        etabli::Vector2DRenderer &renderer,
        const bool before) const {
        if (!before) {
            return;
        }
        renderer.setPenColor(Theme::SOURCE_EDITOR_BACKGROUND_COLOR());
        renderer.drawRect(rect);
        const auto &font = getFont();
        if ((font == nullptr) || (lineHeight <= 0.0f) || (charWidth <= 0.0f) || (codeRect.width <= 0.0f) ||
            (codeRect.height <= 0.0f)) {
            return;
        }
        const auto scale = getFontScale();
        const auto lineNumberX = [this, &font, scale](const std::string &number) {
            return codeRect.x - (GUTTER_PADDING + font->getSize(number, scale).x) / getAspectRatio();
        };
        const auto first = firstLine();
        const auto column = firstColumn();
        const auto lastColumn = column + visibleColumns() + 1;
        const auto rows = std::min(visibleLines() + 1, lines.size() - first);

        auto displayed = std::vector<DisplayLine>{};
        displayed.reserve(rows);
        for (auto row = std::size_t{0}; row < rows; row++) {
            displayed.push_back(expand(lines[first + row]));
        }

        const auto lineY = [this](const std::size_t row) {
            return codeRect.y + codeRect.height - static_cast<float>(row + 1) * lineHeight;
        };
        for (auto row = std::size_t{0}; row < rows && first + row < gitLineMarkers.size(); ++row) {
            switch (gitLineMarkers[first + row]) {
            case GitLineChange::NONE:
                continue;
            case GitLineChange::ADDED:
                renderer.setPenColor(gitPalette.added);
                break;
            case GitLineChange::MODIFIED:
                renderer.setPenColor(gitPalette.modified);
                break;
            case GitLineChange::DELETED:
                renderer.setPenColor(gitPalette.deleted);
                break;
            case GitLineChange::UNTRACKED:
                renderer.setPenColor(gitPalette.untracked);
                break;
            }
            auto y = lineY(row);
            auto height = lineHeight;
            if (gitLineMarkers[first + row] == GitLineChange::DELETED) {
                height = lineHeight * 0.35f;
                y += lineHeight - height;
            }
            auto clipped = Rect{};
            clipped.intersect(
                {gitMarkerRect.x + gitMarkerRect.width * 0.25f, y, gitMarkerRect.width * 0.5f, height},
                gitMarkerRect);
            if (clipped.width > 0.0f && clipped.height > 0.0f) {
                renderer.drawRect(clipped);
            }
        }
        const auto columnX = [this, column](const std::size_t position) {
            return codeRect.x + (static_cast<float>(position) - static_cast<float>(column)) * charWidth;
        };
        const auto fill = [this, &renderer](const etabli::Rect &area) {
            auto clipped = etabli::Rect{};
            clipped.intersect(area, codeRect);
            if ((clipped.width > 0.0f) && (clipped.height > 0.0f)) {
                renderer.drawRect(clipped);
            }
        };
        const auto columnAt = [](const DisplayLine &display, const std::size_t index) {
            return display.columns[std::min(index, display.columns.size() - 1)];
        };

        const auto gutter = etabli::Rect{codeRect.x - gutterWidth, codeRect.y, gutterWidth, codeRect.height};
        if (gutterWidth > 0.0f) {
            renderer.setPenColor(Theme::SOURCE_EDITOR_GUTTER_COLOR());
            renderer.drawRect(gutter);
        }

        if (isFocused() && !hasSelection() && (caret.line >= first) && (caret.line < (first + rows))) {
            renderer.setPenColor(Theme::SOURCE_EDITOR_GUTTER_COLOR());
            fill({codeRect.x, lineY(caret.line - first), codeRect.width, lineHeight});
        }

        if (const auto line = debugMarkers.executionLine; line && *line > first && *line - first <= rows) {
            renderer.setPenColor(Theme::EXECUTION_LINE_COLOR);
            fill({codeRect.x, lineY(*line - first - 1), codeRect.width, lineHeight});
        }

        if (!searchRanges.empty()) {
            auto color = Theme::SOURCE_EDITOR_HIGHLIGHT_COLOR();
            color.a *= 0.45f;
            renderer.setPenColor(color);
            auto match = std::lower_bound(
                searchRanges.begin(),
                searchRanges.end(),
                first,
                [](const SearchRange &range, std::size_t line) { return range.second.line < line; });
            for (; match != searchRanges.end() && match->first.line < first + rows; ++match) {
                const auto &[start, end] = *match;
                for (auto line = std::max(first, start.line); line <= end.line && line < first + rows; ++line) {
                    const auto &display = displayed[line - first];
                    const auto from = line == start.line ? columnAt(display, start.column) : std::size_t{0};
                    const auto to = line == end.line ? columnAt(display, end.column) : display.columns.back() + 1;
                    fill(
                        {columnX(from),
                         lineY(line - first),
                         static_cast<float>(std::max(std::size_t{1}, to - from)) * charWidth,
                         lineHeight});
                }
            }
        }

        if (hasSelection()) {
            const auto start = getSelectionStart();
            const auto end = getSelectionEnd();
            if (searchRanges.empty() && start.line == end.line) {
                const auto selected = getSelectedText();
                if (std::ranges::any_of(selected, [](const unsigned char c) { return !std::isspace(c); })) {
                    renderer.setPenColor(Theme::SOURCE_EDITOR_GUTTER_COLOR());
                    for (auto row = std::size_t{0}; row < rows; row++) {
                        const auto index = first + row;
                        const auto &line = lines[index];
                        const auto &display = displayed[row];
                        for (auto match = line.find(selected); match != std::string::npos;
                             match = line.find(selected, match + 1)) {
                            if (index == start.line && match == start.column) {
                                continue;
                            }
                            const auto from = columnAt(display, match);
                            const auto to = columnAt(display, match + selected.size());
                            if (to <= from) {
                                continue;
                            }
                            fill({columnX(from), lineY(row), static_cast<float>(to - from) * charWidth, lineHeight});
                        }
                    }
                }
            }
            renderer.setPenColor(Theme::SOURCE_EDITOR_HIGHLIGHT_COLOR());
            for (auto row = std::size_t{0}; row < rows; row++) {
                const auto index = first + row;
                if ((index < start.line) || (index > end.line)) {
                    continue;
                }
                const auto &display = displayed[row];
                const auto from = index == start.line ? columnAt(display, start.column) : std::size_t{0};
                const auto to = index == end.line ? columnAt(display, end.column)
                                                  : columnAt(display, display.columns.size()) + 1;
                if (to <= from) {
                    continue;
                }
                fill({columnX(from), lineY(row), static_cast<float>(to - from) * charWidth, lineHeight});
            }
        }

        if (breakpointGutterWidth > 0.0f) {
            renderer.setPenColor(Theme::BREAKPOINT_COLOR);
            const auto radius = std::min(
                lineHeight * Theme::BREAKPOINT_RADIUS_LINE_RATIO,
                breakpointGutterWidth * getAspectRatio() * Theme::BREAKPOINT_RADIUS_GUTTER_RATIO);
            for (auto point = debugMarkers.breakpoints.upper_bound(first);
                 point != debugMarkers.breakpoints.end() && *point - first <= rows;
                 ++point) {
                const auto y = lineY(*point - first - 1) + lineHeight * 0.5f;
                if (y - radius >= gutter.y && y + radius <= gutter.y + gutter.height) {
                    renderer.drawCircle({gutter.x + breakpointGutterWidth * 0.5f, y}, radius);
                }
            }
        }

        if (lineNumbers && gutterWidth > 0.0f) {
            for (auto row = std::size_t{0}; row < rows; row++) {
                const auto index = first + row;
                const auto number = std::to_string(index + 1);
                renderer.setPenColor(Theme::SOURCE_EDITOR_TEXT_COLOR());
                renderer.drawText(number, *font, scale, lineNumberX(number), lineY(row), gutter);
            }
        }

        for (auto row = std::size_t{0}; row < rows; row++) {
            const auto &display = displayed[row];
            const auto y = lineY(row);
            const auto columns = display.offsets.size() - 1;
            const auto drawPart = [&](const std::size_t from, const std::size_t to, const etabli::Color &color) {
                const auto begin = std::max(from, column);
                const auto end = std::min(std::min(to, lastColumn), columns);
                if (end <= begin) {
                    return;
                }
                const auto text = display.text.substr(
                    display.offsets[begin],
                    display.offsets[end] - display.offsets[begin]);
                if (text.find_first_not_of(' ') == std::string::npos) {
                    return;
                }
                renderer.setPenColor(color);
                renderer.drawText(text, *font, scale, columnX(begin), y, codeRect, TextDirection::LTR);
            };
            auto position = std::size_t{0};
            for (const auto &token : linesInfo[first + row].tokens) {
                const auto start = columnAt(display, token.start);
                const auto end = columnAt(display, token.start + token.length);
                if (start > position) {
                    drawPart(position, start, tokenColor(TokenType::TEXT));
                }
                drawPart(start, end, tokenColor(token.type));
                position = std::max(position, end);
            }
            if (position < columns) {
                drawPart(position, columns, tokenColor(TokenType::TEXT));
            }
        }

        for (const auto &diagnostic : diagnostics) {
            const auto begin = std::max(first, diagnostic.line);
            const auto end = std::min(first + rows, diagnostic.endLine + 1);
            renderer.setPenColor(
                diagnostic.severity == 1 ? Theme::SOURCE_EDITOR_ERROR_COLOR() : Color{0.92f, 0.65f, 0.18f, 1.0f});
            for (auto line = begin; line < end; ++line) {
                const auto &display = displayed[line - first];
                const auto from = line == diagnostic.line ? columnAt(display, diagnostic.column) : std::size_t{0};
                const auto to = line == diagnostic.endLine ? columnAt(display, diagnostic.endColumn)
                                                           : display.columns.back();
                fill(
                    {columnX(from),
                     lineY(line - first),
                     static_cast<float>(std::max(from + 1, to) - from) * charWidth,
                     std::max(1.0f, lineHeight / 13.0f)});
            }
        }

        if (definitionResolved && definitionRange && !completionRequested) {
            const auto &[start, end] = *definitionRange;
            if (start.line >= first && start.line < first + rows) {
                const auto row = start.line - first;
                const auto from = std::max(column, columnAt(displayed[row], start.column));
                const auto to = std::min(lastColumn, columnAt(displayed[row], end.column));
                if (to > from) {
                    renderer.setPenColor(Theme::SOURCE_EDITOR_TEXT_COLOR());
                    fill({columnX(from), lineY(row), static_cast<float>(to - from) * charWidth, lineHeight / 16.0f});
                }
            }
        }

        if (isFocused() && (caret.line >= first) && (caret.line < (first + rows))) {
            const auto position = columnAt(displayed[caret.line - first], caret.column);
            if ((position >= column) && (position <= lastColumn)) {
                renderer.setPenColor(Theme::SOURCE_EDITOR_TEXT_COLOR());
                fill({columnX(position), lineY(caret.line - first), CARET_WIDTH / getAspectRatio(), lineHeight});
            }
        }
    }
}
