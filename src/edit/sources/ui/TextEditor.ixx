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

export module etabli.edit.sources.source_editor_widget;

import std;
import etabli.edit.sources.debug_actions;
import etabli.edit.sources.git_line_diff;
import etabli.edit.ui.theme;
import etabli.ui;
import etabli.native_window;
import etabli.window_event;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.edit.sources.text_position;
import etabli.edit.sources.lsp_types;
import etabli.edit.sources.completion_popup;
import etabli.timer;
import etabli.edit.sources.indentation;
import etabli.syntax;
export namespace etabli::edit {

    enum class LanguageAction {
        DEFINITION,
        REFERENCES,
        RENAME,
        FORMAT,
        DOCUMENT_SYMBOLS,
        WORKSPACE_SYMBOLS,
        SIGNATURE
    };

    class TextEditor : public etabli::ui::Widget {
    public:
        using ChangeCallback = std::function<void()>;

        using Position = TextPosition;

        static etabli::Color tokenColor(TokenType type);

        static constexpr std::size_t MAX_UNDO{200};
        static constexpr std::size_t DEFAULT_TAB_SIZE{4};
        static constexpr float WHEEL_LINES{1.0f};
        static constexpr std::chrono::milliseconds MULTI_CLICK_DELAY{400};

        TextEditor(const GitMarkerColors &gitPalette = {});

        void setText(
            const std::string &text,
            bool preserveView = false);

        std::string getText() const;

        void replaceText(const std::string &text);

        void normalizeForSave();

        const auto &getLines() const { return lines; }

        auto getLineCount() const { return lines.size(); }

        const std::string &getLine(std::size_t index) const;

        void clear();

        void setFileName(const std::string &fileName);

        const auto &getFileName() const { return fileName; }

        void setLanguage(const std::string &language);

        const std::string &getLanguage() const;

        void setHighlighter(const std::shared_ptr<SyntaxHighlighter> &highlighter);

        const auto &getHighlighter() const { return highlighter; }

        auto getTextRevision() const { return textRevision; }

        auto isModified() const { return modified; }

        void setModified(bool modified);

        auto isReadOnly() const { return readOnly; }

        void setReadOnly(bool readOnly);

        void setGitLineMarkers(std::vector<GitLineChange> markers);

        void setLineNumbers(bool show);
        void setOnBreakpointToggle(std::function<void(std::size_t)> callback);
        void setDebugMarkers(DebugSourceMarkers markers);

        auto hasLineNumbers() const { return lineNumbers; }

        void setTabSize(std::size_t size);

        auto getTabSize() const { return tabSize; }

        void setInsertSpaces(const bool insertSpaces) { this->insertSpaces = insertSpaces; }

        auto isInsertSpaces() const { return insertSpaces; }

        auto getCaret() const { return caret; }
        auto getCaretDisplayColumn() const { return columnOf(lines[caret.line], caret.column); }

        void setCaret(
            const Position &position,
            bool extendSelection = false,
            bool navigate = false);
        void restorePosition(const Position &position);

        using NavigationCallback = std::function<void(Position, Position)>;

        void setOnNavigation(const NavigationCallback &callback) { onNavigation = callback; }
        void setOnLineDoubleClick(std::function<bool(std::size_t)> callback) {
            onLineDoubleClick = std::move(callback);
        }

        void goToLine(
            std::size_t line,
            std::optional<std::size_t> utf16Column = {});
        bool hasSelection() const { return caret != anchor; }

        Position getSelectionStart() const { return std::min(caret, anchor); }

        Position getSelectionEnd() const { return std::max(caret, anchor); }

        std::string getSelectedText() const;

        using SearchRange = std::pair<Position, Position>;

        void setSearchRanges(std::vector<SearchRange> ranges);
        void selectAll();

        void selectWordAt(const Position &position);

        void selectLine(std::size_t line);

        void clearSelection();

        void insertText(const std::string &text);

        void deleteSelection();

        void copyToClipboard() const;

        void cutToClipboard();

        void pasteFromClipboard();

        void toggleComment();

        void indentSelection(bool unindent);

        bool canUndo() const { return !readOnly && !undoStack.empty(); }

        bool canRedo() const { return !redoStack.empty(); }

        void undo();

        void redo();

        void ensureCaretVisible() const;

        void scrollCaretToTop() const;

        void scrollCaretToCenter() const;

        void setOnTextChange(const ChangeCallback &callback) { onTextChange = callback; }

        void setOnUndoAvailabilityChange(const ChangeCallback &callback) { onUndoAvailabilityChange = callback; }

        void setOnCaretMove(const ChangeCallback &callback) { onCaretMove = callback; }

        using CompletionRequest = std::function<void(std::size_t, Position)>;
        using HoverRequest = std::function<void(std::size_t, Position)>;
        using LanguageActionHandler = std::function<void(LanguageAction, Position)>;

        void setOnCompletionRequest(CompletionRequest callback) { onCompletionRequest = std::move(callback); }
        void setOnHoverRequest(HoverRequest callback) { onHoverRequest = std::move(callback); }
        void setOnDefinitionRequest(HoverRequest callback);
        void setOnLanguageAction(LanguageActionHandler callback) { onLanguageAction = std::move(callback); }

        void showCompletion(
            std::size_t generation,
            const std::vector<CompletionItem> &items);
        void showDefinitionHover(std::size_t generation);
        void showHover(
            std::size_t generation,
            const std::string &text);
        void showSignature(const std::string &text);
        void setDiagnostics(std::vector<Diagnostic> diagnostics);

        void onAttach() override;

        void onDetach() override;

        void onResize() override;

        void onGotFocus() override;

        void onLostFocus() override;
        void onHide() override;
        void onMouseLeave() override;
        bool onMouseMove(
            std::uint32_t buttonsState,
            float x,
            float y) override;

        bool onKeyDown(etabli::KeyCode key) override;
        bool onShortcutKey(
            const Key &key,
            const ui::Widget &focusedWidget) override;
        bool onKeyUp(etabli::KeyCode key) override;

        bool onTextInput(const std::string &text) override;

        bool onMouseDown(
            etabli::MouseButton button,
            float x,
            float y) override;

        bool onMouseUp(
            etabli::MouseButton button,
            float x,
            float y) override;

        void draw(
            etabli::ui::UIResource &resources,
            etabli::Vector2DRenderer &renderer,
            bool before) const override;

        bool eventMouseMove(
            std::uint32_t buttonsState,
            float x,
            float y) override;

    private:
        static constexpr float LINE_HEIGHT_SCALE{1.25f};
        static constexpr float GUTTER_PADDING{6.0f};
        static constexpr float CARET_WIDTH{2.0f};
        struct LineInfo {
            std::vector<Token> tokens;
            std::uint32_t state{SyntaxHighlighter::STATE_NONE};
        };

        struct UndoEntry {
            std::vector<std::string> lines;
            Position caret;
            Position anchor;
        };

        enum class EditKind {
            NONE,
            TYPING,
            DELETING,
            OTHER,
        };

        struct DisplayLine {
            std::string text;
            std::vector<std::size_t> columns;
            std::vector<std::size_t> offsets;
        };

        std::vector<std::string> lines{1};
        std::vector<LineInfo> linesInfo{1};
        std::shared_ptr<SyntaxHighlighter> highlighter;
        std::shared_ptr<IndentationRules> indentation;
        std::string fileName;
        bool automaticHighlighter{true};
        Position caret;
        Position anchor;
        bool selecting{false};
        bool textCursorActive{false};
        bool centerCaretPending{false};
        bool readOnly{false};
        std::size_t textRevision{0};
        bool modified{false};
        bool lineNumbers{true};
        bool insertSpaces{true};
        std::size_t tabSize{DEFAULT_TAB_SIZE};
        std::size_t longestLine{0};
        std::size_t goalColumn{0};
        std::vector<UndoEntry> undoStack;
        std::vector<UndoEntry> redoStack;
        EditKind lastEdit{EditKind::NONE};
        Position lastEditCaret;

        std::vector<SearchRange> searchRanges;
        ChangeCallback onTextChange;
        ChangeCallback onCaretMove;
        ChangeCallback onUndoAvailabilityChange;
        NavigationCallback onNavigation;
        std::function<bool(std::size_t)> onLineDoubleClick;
        Position lastClickPosition;
        std::chrono::steady_clock::time_point lastClickTime{};
        std::uint32_t clickCount{0};
        std::shared_ptr<etabli::ui::VScrollBar> vScroll;
        std::shared_ptr<etabli::ui::HScrollBar> hScroll;
        std::shared_ptr<etabli::ui::Widget> textArea;

        float lineHeight{0.0f};
        float charWidth{0.0f};
        float gutterWidth{0.0f};
        float breakpointGutterWidth{};
        DebugSourceMarkers debugMarkers;
        std::function<void(std::size_t)> onBreakpointToggle;
        etabli::Rect codeRect{};
        etabli::Rect gitMarkerRect{};
        GitMarkerColors gitPalette;
        std::vector<GitLineChange> gitLineMarkers;
        std::optional<std::size_t> gitHoverLine;

        CompletionRequest onCompletionRequest;
        HoverRequest onHoverRequest;
        HoverRequest onDefinitionRequest;
        std::optional<etabli::Point2D> definitionPointer;
        std::optional<std::pair<Position, Position>> definitionRange;
        std::size_t definitionGeneration{};
        unsigned int definitionControlKeys{};
        bool definitionControlHeld{};
        bool definitionResolved{};
        LanguageActionHandler onLanguageAction;
        std::size_t completionGeneration{0};
        std::size_t hoverGeneration{0};
        bool completionRequested{false};
        std::shared_ptr<Timer> completionTimer;
        std::shared_ptr<Timer> hoverTimer;
        std::shared_ptr<CompletionPopup> completionPopup;
        std::shared_ptr<ui::Tooltip> hoverTooltip;
        std::optional<Position> hoverPosition;
        float hoverX{0.0f};
        float hoverY{0.0f};
        std::vector<Diagnostic> diagnostics;

        void updateTextCursor(bool active);
        void requestCompletion(bool immediate);
        void dismissCompletion();
        void acceptCompletion();
        void dismissHover();
        bool updateDefinitionControl(
            etabli::KeyCode key,
            bool pressed);
        void updateDefinitionHover();
        void dismissDefinitionHover();
        std::pair<
            Position,
            Position>
        definitionSymbolRange(Position position) const;
        bool showGitMarkerHint(
            float x,
            float y);
        void showLanguageMenu(
            float x,
            float y);
        std::optional<Position> hoverPositionAt(
            float x,
            float y) const;

        static bool isContinuation(char character);
        static std::size_t previousChar(
            const std::string &line,
            std::size_t index);
        static std::size_t nextChar(
            const std::string &line,
            std::size_t index);
        static bool isWordChar(char character);
        static bool isSpaceChar(char character);
        static bool isSymbolChar(char character);
        static std::vector<std::string> splitLines(const std::string &text);
        static std::size_t leadingIndentSize(
            std::string_view line,
            std::size_t tabSize);
        std::size_t documentLine(std::size_t line) const;

        void updateMetrics();

        void updateScrollBars() const;

        void centerCaretVertically();

        std::size_t visibleLines() const;

        std::size_t visibleColumns() const;

        std::size_t firstLine() const;

        std::size_t firstColumn() const;

        void updateFileHighlighter();

        void rebuildHighlighting();

        void updateHighlighting(
            std::size_t from,
            std::size_t count = 1);

        void textChanged(
            std::size_t from,
            std::size_t count = 1);

        void updateLongestLine(
            std::size_t from,
            std::size_t to);

        void recomputeLongestLine();

        std::size_t columnOf(
            const std::string &line,
            std::size_t index) const;

        std::size_t indexOf(
            const std::string &line,
            std::size_t column) const;

        DisplayLine expand(const std::string &line) const;

        Position positionAt(
            float x,
            float y) const;

        Position clampPosition(const Position &position) const;

        Position wordBoundary(
            const Position &from,
            bool forward) const;

        Position endPosition() const;

        void moveCaret(
            const Position &position,
            bool extend);

        void caretMoved();

        void notifyUndoAvailability(bool wasAvailable) const;

        void pushUndo(EditKind kind);

        void applyHistory(
            std::vector<UndoEntry> &from,
            std::vector<UndoEntry> &to);

        void insertNewLine();

        std::pair<
            std::size_t,
            std::size_t>
        selectedLines() const;

        void duplicateLines(bool currentLineOnly);

        void moveLines(bool down);

        void insertLineAbove();

        Position insertAt(
            const Position &at,
            const std::string &text);

        void deleteRange(
            const Position &from,
            const Position &to);

        void deleteCurrentLine();

        void deleteBefore(bool word = false);

        void deleteAfter(bool word = false);

        bool scrollWithWheel(
            etabli::MouseButton button,
            float x,
            float y,
            float notches) const;

        std::uint32_t clickCountAt(const Position &position);

        void toggleLineComment(const std::string &prefix);

        void toggleBlockComment(
            const std::string &open,
            const std::string &close);
    };

}
