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

export module etabli.ui.terminal_panel;

import std;
import etabli.resources.font;
import etabli.ui.button;
import etabli.ui.key_chord;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.ui.core;
import etabli.ui.scroll_bar;
import etabli.ui.tab_bar;
import etabli.ui.tooltip;
import etabli.ui.uiresource;
import etabli.window_event;
import etabli.term.emulator;
import etabli.term.session;

export namespace etabli::ui {

    struct TerminalStyle {
        std::shared_ptr<Font> font;
        float fontScale{0.7f};
        float tabPadding{};
        Color background{0.0f, 0.0f, 0.0f, 1.0f};
        Color foreground{0.09019608f, 0.94117647f, 0.09411765f, 1.0f};
        Color cursor{foreground};
        Color selection{0.20f, 0.32f, 0.56f, 1.0f};
    };

    struct TerminalPanelOptions {
        std::function<std::shared_ptr<Widget>(Widget &)> createToolbar;
        std::function<std::shared_ptr<Button>(const std::string &)> createIconButton;
        std::function<std::filesystem::path(const Widget &)> getWorkingDirectory;
        std::function<int(const Key &)> tabNavigationStep;
        std::function<void(const Widget &, const std::string &)> onStartFailed;
        std::shared_ptr<VScrollBar> externalScrollBar;
        bool externalSession{};
        std::optional<KeyChord> newTabShortcut;
        std::string toolbarButtonResource;
    };

    class TerminalPanel : public ui::Widget {
    public:
        TerminalPanel(
            TerminalStyle style,
            ui::TooltipManager &tooltips,
            TerminalPanelOptions options = {});

        void setTerminalStyle(TerminalStyle style);
        void setTerminalFontScale(float scale);

        void addTerminal(
            const std::vector<std::string> &arguments = {},
            const std::filesystem::path &directory = {});

        void displaySession(const std::shared_ptr<TerminalSession> &source);

        void setOnHiddenOutput(std::function<void()> callback);

        void onShow() override;

        void onDetach() override;

        void onAttach() override;

        void onResize() override;

        void onMove() override;

        void onGotFocus() override;

        void onLostFocus() override;

        bool onShortcutKey(
            const Key &key,
            const Widget &focusedWidget) override;

        bool onTextInput(const std::string &text) override;

        bool onMouseDown(
            MouseButton button,
            float x,
            float y) override;

        bool onMouseUp(
            MouseButton button,
            float x,
            float y) override;

        void draw(
            ui::UIResource &resources,
            Vector2DRenderer &renderer,
            bool before) const override;

    protected:
        bool onMouseMove(
            std::uint32_t buttonsState,
            float x,
            float y) override;

    private:
        struct Position {
            std::size_t line{0};
            std::size_t column{0};

            bool operator==(const Position &other) const = default;
            auto operator<=>(const Position &other) const = default;
        };

        struct Terminal {
            std::size_t id;
            std::shared_ptr<TerminalSession> session;
            std::filesystem::path workingDirectory;
            std::string title;
            std::string labelText;
            float scroll{0.0f};
            bool atBottom{true};
            bool exitReported{false};
        };

        static constexpr std::size_t TERMINAL_MAX_TAB_LABEL{48};
        static constexpr std::size_t TERMINAL_MIN_TAB_LABEL{3};
        static constexpr float TERMINAL_WHEEL_LINES{1.0f};
        static constexpr float TERMINAL_DIM_OPACITY{0.65f};
        static constexpr float TERMINAL_MARK_THICKNESS{0.06f};
        static constexpr float TERMINAL_MIN_CURSOR_THICKNESS{1.0f};
        static constexpr float TERMINAL_STRIKE_OFFSET{0.45f};

        TerminalStyle terminalStyle;
        ui::TooltipManager &tooltips;
        TerminalPanelOptions options;
        std::vector<TooltipManager::HoverRegistration> toolbarTooltips;
        std::vector<TooltipManager::HoverRegistration> tabTooltips;
        std::function<void()> onHiddenOutput;
        std::vector<Terminal> terminals;
        std::size_t current{0};
        std::size_t nextTerminalId{1};
        std::size_t tabLabelChars{TERMINAL_MAX_TAB_LABEL};
        bool fittingTabs{false};
        std::shared_ptr<TerminalSession> session;

        std::shared_ptr<ui::Widget> terminalArea;
        std::shared_ptr<ui::VScrollBar> scrollBar;
        std::shared_ptr<ui::TabBar> tabBar;

        float lineHeight{0.0f};
        float charWidth{0.0f};
        Rect gridRect{};
        std::size_t columns{TerminalEmulator::DEFAULT_COLUMNS};
        std::size_t rows{TerminalEmulator::DEFAULT_ROWS};

        Position selectionAnchor{};
        Position selectionCaret{};
        bool selecting{false};
        bool hasSelection{false};
        bool startScheduled{false};
        bool outputRefreshScheduled{false};

        std::filesystem::path workingDirectory(const Terminal &terminal) const;
        void applyTerminalStyle();
        void reportStartFailure(TerminalSession &session) const;
        void clearTooltips(std::vector<TooltipManager::HoverRegistration> &registrations);

        static void appendUtf8(
            std::string &text,
            char32_t character);
        static std::size_t utf8Count(const std::string &text);
        static std::size_t utf8Offset(
            const std::string &text,
            std::size_t index);
        static std::string shortenTitle(
            const std::string &title,
            std::size_t maxCharacters);

        void closeTerminal(std::int32_t index);
        bool restart(std::size_t index);

        static std::string lineText(
            const TerminalLine &line,
            std::size_t from,
            std::size_t to);
        void clearTerminal();

        void connectSession(const std::shared_ptr<TerminalSession> &session);

        void scheduleStart();

        void showTerminal(std::size_t index);

        void rebuildTabs();

        std::string tabLabelText(
            std::size_t index,
            std::size_t characterLimit) const;

        void fitTabs();

        void saveScrollPosition();

        void restoreScrollPosition() const;

        void updateMetrics();

        void updateScrollBar(bool toBottom) const;

        std::size_t firstDisplayedLine() const;

        bool isAtBottom() const;

        void outputReceived(const std::shared_ptr<TerminalSession> &source);

        void send(const std::string &text) const;

        Position positionAt(
            float x,
            float y) const;

        std::string getSelectedText() const;

        void copySelection() const;

        void pasteClipboard() const;

        void clearSelection();

        bool isSelected(
            std::size_t line,
            std::size_t column) const;

        bool reportMouse(
            MouseButton button,
            float x,
            float y,
            bool pressed) const;

        bool sendMouseReport(
            int code,
            float x,
            float y,
            bool released) const;

        bool scrollWithWheel(
            MouseButton button,
            float x,
            float y,
            float notches) const;

        Color resolve(
            const TerminalColor &color,
            bool background,
            std::uint8_t attributes) const;
    };

}
