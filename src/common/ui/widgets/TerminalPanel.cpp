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

module etabli.ui.terminal_panel;

import std;
import etabli.context;
import etabli.deferred_actions;
import etabli.term.emulator;
import etabli.term.session;
import etabli.locale;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.ui.button;
import etabli.ui.scroll_bar;
import etabli.ui.theme_document;
import etabli.ui.tooltip;
import etabli.ui.uiresource;
import etabli.ui.value_select;
import etabli.native_window;
import etabli.resources.font;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.key_chord;
import etabli.ui.tab_bar;
import etabli.ui.text;
import etabli.window_event;

namespace etabli::ui {
    namespace {
        Color terminalRgbColor(
            const std::uint8_t red,
            const std::uint8_t green,
            const std::uint8_t blue) {
            constexpr float scale{1.0f / 255.0f};
            return ThemeDocument::srgbToLinear({red * scale, green * scale, blue * scale, 1.0f});
        }

        Color terminalPaletteColor(const std::uint8_t index) {
            static constexpr std::array<Color, 16> ansiColors{{
                {0.0f, 0.0f, 0.0f, 1.0f},
                {170.0f / 255.0f, 0.0f, 0.0f, 1.0f},
                {0.0f, 170.0f / 255.0f, 0.0f, 1.0f},
                {170.0f / 255.0f, 85.0f / 255.0f, 0.0f, 1.0f},
                {0.0f, 0.0f, 170.0f / 255.0f, 1.0f},
                {170.0f / 255.0f, 0.0f, 170.0f / 255.0f, 1.0f},
                {0.0f, 170.0f / 255.0f, 170.0f / 255.0f, 1.0f},
                {170.0f / 255.0f, 170.0f / 255.0f, 170.0f / 255.0f, 1.0f},
                {85.0f / 255.0f, 85.0f / 255.0f, 85.0f / 255.0f, 1.0f},
                {1.0f, 85.0f / 255.0f, 85.0f / 255.0f, 1.0f},
                {85.0f / 255.0f, 1.0f, 85.0f / 255.0f, 1.0f},
                {1.0f, 1.0f, 85.0f / 255.0f, 1.0f},
                {85.0f / 255.0f, 85.0f / 255.0f, 1.0f, 1.0f},
                {1.0f, 85.0f / 255.0f, 1.0f, 1.0f},
                {85.0f / 255.0f, 1.0f, 1.0f, 1.0f},
                {1.0f, 1.0f, 1.0f, 1.0f},
            }};
            if (index < ansiColors.size()) {
                return ThemeDocument::srgbToLinear(ansiColors[index]);
            }
            if (index < 232) {
                constexpr std::uint8_t levels[]{0, 95, 135, 175, 215, 255};
                const auto value = index - 16;
                return terminalRgbColor(levels[value / 36], levels[(value / 6) % 6], levels[value % 6]);
            }
            const auto gray = static_cast<std::uint8_t>(8 + (index - 232) * 10);
            return terminalRgbColor(gray, gray, gray);
        }

    }

    void TerminalPanel::appendUtf8(
        std::string &text,
        const char32_t character) {
        const auto code = static_cast<std::uint32_t>(character);
        if (code < 0x80) {
            text += static_cast<char>(code);
        } else if (code < 0x800) {
            text += static_cast<char>(0xC0 | (code >> 6));
            text += static_cast<char>(0x80 | (code & 0x3F));
        } else if (code < 0x10000) {
            text += static_cast<char>(0xE0 | (code >> 12));
            text += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
            text += static_cast<char>(0x80 | (code & 0x3F));
        } else {
            text += static_cast<char>(0xF0 | (code >> 18));
            text += static_cast<char>(0x80 | ((code >> 12) & 0x3F));
            text += static_cast<char>(0x80 | ((code >> 6) & 0x3F));
            text += static_cast<char>(0x80 | (code & 0x3F));
        }
    }

    std::size_t TerminalPanel::utf8Count(const std::string &text) {
        return static_cast<std::size_t>(
            std::ranges::count_if(text, [](const char c) { return (static_cast<unsigned char>(c) & 0xC0) != 0x80; }));
    }

    std::size_t TerminalPanel::utf8Offset(
        const std::string &text,
        const std::size_t index) {
        auto characters = std::size_t{0};
        for (auto offset = std::size_t{0}; offset < text.size(); offset++) {
            if ((static_cast<unsigned char>(text[offset]) & 0xC0) == 0x80) {
                continue;
            }
            if (characters == index) {
                return offset;
            }
            characters++;
        }
        return text.size();
    }

    std::string TerminalPanel::shortenTitle(
        const std::string &title,
        const std::size_t maxCharacters) {
        auto text = std::string{};
        for (const auto c : title) {
            if (static_cast<unsigned char>(c) >= 0x20) {
                text += c;
            }
        }
        while (!text.empty() && (text.back() == ' ')) {
            text.pop_back();
        }
        if ((maxCharacters <= 3) || (utf8Count(text) <= maxCharacters)) {
            return text;
        }
        if (text.contains('/')) {
            return "..." + text.substr(utf8Offset(text, utf8Count(text) - (maxCharacters - 3)));
        }
        return text.substr(0, utf8Offset(text, maxCharacters - 3)) + "...";
    }

    struct KeySequence {
        std::string normal;
        std::string application;
    };

    const std::map<KeyCode, KeySequence> KEY_SEQUENCES{
        {KeyCode::up, {"\x1b[A", "\x1bOA"}},       {KeyCode::down, {"\x1b[B", "\x1bOB"}},
        {KeyCode::right, {"\x1b[C", "\x1bOC"}},    {KeyCode::left, {"\x1b[D", "\x1bOD"}},
        {KeyCode::home, {"\x1b[H", "\x1bOH"}},     {KeyCode::end, {"\x1b[F", "\x1bOF"}},
        {KeyCode::insert, {"\x1b[2~", "\x1b[2~"}}, {KeyCode::deleteKey, {"\x1b[3~", "\x1b[3~"}},
        {KeyCode::pageUp, {"\x1b[5~", "\x1b[5~"}}, {KeyCode::pageDown, {"\x1b[6~", "\x1b[6~"}},
        {KeyCode::f1, {"\x1bOP", "\x1bOP"}},       {KeyCode::f2, {"\x1bOQ", "\x1bOQ"}},
        {KeyCode::f3, {"\x1bOR", "\x1bOR"}},       {KeyCode::f4, {"\x1bOS", "\x1bOS"}},
        {KeyCode::f5, {"\x1b[15~", "\x1b[15~"}},   {KeyCode::f6, {"\x1b[17~", "\x1b[17~"}},
        {KeyCode::f7, {"\x1b[18~", "\x1b[18~"}},   {KeyCode::f8, {"\x1b[19~", "\x1b[19~"}},
        {KeyCode::f9, {"\x1b[20~", "\x1b[20~"}},   {KeyCode::f10, {"\x1b[21~", "\x1b[21~"}},
        {KeyCode::f11, {"\x1b[23~", "\x1b[23~"}},  {KeyCode::f12, {"\x1b[24~", "\x1b[24~"}},
    };

    TerminalPanel::TerminalPanel(
        TerminalStyle style,
        ui::TooltipManager &tooltips,
        TerminalPanelOptions options)
        : terminalStyle{std::move(style)},
          tooltips{tooltips},
          options{std::move(options)} {
        customDraw = true;
        allowFocus = true;
        consumeMouseEvent = true;
        mouseMoveOnFocus = true;
    }

    void TerminalPanel::setOnHiddenOutput(std::function<void()> callback) { onHiddenOutput = std::move(callback); }

    void TerminalPanel::setTerminalStyle(TerminalStyle style) {
        terminalStyle = std::move(style);
        if (isAttached()) {
            applyTerminalStyle();
            onResize();
            refresh();
        }
    }

    void TerminalPanel::setTerminalFontScale(const float scale) {
        terminalStyle.fontScale = scale;
        if (isAttached()) {
            setFontScale(scale);
            onResize();
            refresh();
        }
    }

    void TerminalPanel::applyTerminalStyle() {
        if (terminalStyle.font) {
            const auto gridFont = terminalStyle.font->clone();
            gridFont->setOutlineWidthRelative(0.0f);
            gridFont->setOutlineWidthAbsolute(0.0f);
            gridFont->setOutlineBlur(0.0f);
            gridFont->setRoundedOutline(gridFont->getRoundedInterior());
            gridFont->setOutlineColor({});
            setFont(gridFont);
        }
        setFontScale(terminalStyle.fontScale);
        if (tabBar) {
            tabBar->setTabPadding(terminalStyle.tabPadding);
        }
    }

    void TerminalPanel::onAttach() {
        applyTerminalStyle();
        setTabStop(false);
        setLayoutDirection(TextDirection::LTR);
        if (!options.externalSession && options.createToolbar && options.createIconButton) {
            const auto toolbar = options.createToolbar(*this);
            const auto clear = toolbar->add(
                options.createIconButton("broom.svg"),
                Alignment::RIGHTCENTER,
                options.toolbarButtonResource);
            const auto restartButton = toolbar->add(
                options.createIconButton("refresh.svg"),
                Alignment::RIGHTCENTER,
                options.toolbarButtonResource);
            const auto add = toolbar->add(
                options.createIconButton("plus.svg"),
                Alignment::RIGHTCENTER,
                options.toolbarButtonResource);
            toolbarTooltips.push_back(tooltips.watch(clear, _T("hint_terminal_clear"), true, true));
            toolbarTooltips.push_back(tooltips.watch(restartButton, _T("hint_terminal_restart"), true, true));
            toolbarTooltips.push_back(tooltips.watch(add, _T("hint_terminal_new"), true, true));
            subscribe(ui::UIEvent::OnClick, clear->id, [this](const auto &) {
                clearTerminal();
                setFocus();
            });
            subscribe(ui::UIEvent::OnClick, restartButton->id, [this](const auto &) {
                restart(current);
                setFocus();
            });
            subscribe(ui::UIEvent::OnClick, add->id, [this](const auto &) { addTerminal(); });

            tabBar = toolbar->create<ui::TabBar>(ui::Alignment::FILL, ui::TabPlacement::TOP);
            tabBar->setTabPadding(terminalStyle.tabPadding);
            subscribe(ui::UIEvent::OnSelectItem, tabBar->id, [this](const auto &event) {
                if (event.payload.index == tabBar->getSelected()) {
                    showTerminal(static_cast<std::size_t>(event.payload.index));
                }
            });
        }

        scrollBar = options.externalScrollBar ? options.externalScrollBar : create<VScrollBar>(Alignment::RIGHT);
        scrollBar->setTabStop(false);
        scrollBar->setStep(1.0f);
        subscribe(ui::UIEvent::OnValueChange, scrollBar->id, [this](const auto &) { refresh(); });
        terminalArea = create<ui::Widget>(ui::Alignment::FILL);
        terminalArea->setDrawBackground(false);
        terminalArea->setConsumeMouseEvent(false);
        gridRect = terminalArea->getRect();
        updateScrollBar(true);
        const auto windowId = getNativeWindow().id;
        subscribe(WindowEvent::RESIZED, [this, windowId](const auto &event) {
            if (event.windowId == windowId) {
                onResize();
            }
        });
    }

    void TerminalPanel::onShow() {
        if (terminalArea == nullptr || !isVisible()) {
            return;
        }
        if (terminals.empty() && !options.externalSession) {
            addTerminal();
        } else {
            setFocus();
            updateMetrics();
        }
    }

    void TerminalPanel::onDetach() {
        clearTooltips(tabTooltips);
        clearTooltips(toolbarTooltips);
        if (session) {
            session->setOnOutput({});
        }
        session.reset();
        terminals.clear();
        terminalArea.reset();
        scrollBar.reset();
        tabBar.reset();
        startScheduled = false;
        outputRefreshScheduled = false;
    }

    std::filesystem::path TerminalPanel::workingDirectory(const Terminal &terminal) const {
        if (terminal.workingDirectory.empty() && options.getWorkingDirectory) {
            return options.getWorkingDirectory(*this);
        }
        return terminal.workingDirectory;
    }

    void TerminalPanel::clearTooltips(std::vector<TooltipManager::HoverRegistration> &registrations) {
        for (const auto &registration : registrations) {
            tooltips.unwatch(registration);
        }
        registrations.clear();
    }

    void TerminalPanel::reportStartFailure(TerminalSession &source) const {
        const auto message = _T("terminal_start_failed");
        source.getEmulator().write(message + "\r\n");
        if (options.onStartFailed) {
            options.onStartFailed(*this, message);
        }
    }

    void TerminalPanel::displaySession(const std::shared_ptr<TerminalSession> &source) {
        if (session) {
            session->setOnOutput({});
        }
        terminals.clear();
        current = 0;
        session = source;
        clearSelection();
        if (source) {
            terminals.push_back({.id = nextTerminalId++, .session = source});
            connectSession(source);
        }
        updateMetrics();
        updateScrollBar(true);
        refresh();
    }

    void TerminalPanel::addTerminal(
        const std::vector<std::string> &arguments,
        const std::filesystem::path &directory) {
        const auto added = std::make_shared<TerminalSession>();
        if (!arguments.empty()) {
            added->setCommand(arguments);
        }
        connectSession(added);
        saveScrollPosition();
        terminals.push_back({.id = nextTerminalId++, .session = added, .workingDirectory = directory});
        current = terminals.size() - 1;
        session = added;
        clearSelection();
        if (terminalArea == nullptr) {
            return;
        }
        rebuildTabs();
        updateMetrics();
        updateScrollBar(true);
        fitTabs();
        if (isAttached()) {
            setFocus();
        }
        refresh();
    }

    void TerminalPanel::closeTerminal(const std::int32_t index) {
        if ((index < 0) || (index >= static_cast<std::int32_t>(terminals.size()))) {
            return;
        }
        const auto closed = static_cast<std::size_t>(index);
        saveScrollPosition();
        terminals[closed].session->stop();
        terminals.erase(terminals.begin() + static_cast<std::ptrdiff_t>(closed));
        if (terminals.empty()) {
            current = 0;
            session.reset();
            clearSelection();
            rebuildTabs();
            updateScrollBar(true);
            refresh();
            return;
        }
        if (current > closed) {
            current--;
        } else if (current == closed) {
            current = std::min(current, terminals.size() - 1);
        }
        session = terminals[current].session;
        clearSelection();
        rebuildTabs();
        restoreScrollPosition();
        fitTabs();
        refresh();
    }

    void TerminalPanel::showTerminal(const std::size_t index) {
        if ((index >= terminals.size()) || (index == current)) {
            return;
        }
        saveScrollPosition();
        current = index;
        session = terminals[current].session;
        clearSelection();
        restoreScrollPosition();
        if (isAttached()) {
            setFocus();
        }
        refresh();
    }

    void TerminalPanel::saveScrollPosition() {
        if ((scrollBar == nullptr) || (current >= terminals.size())) {
            return;
        }
        terminals[current].scroll = scrollBar->getValue();
        terminals[current].atBottom = isAtBottom();
    }

    void TerminalPanel::restoreScrollPosition() const {
        if (current >= terminals.size()) {
            return;
        }
        updateScrollBar(terminals[current].atBottom);
        if ((scrollBar != nullptr) && !terminals[current].atBottom) {
            scrollBar->setValue(std::min(terminals[current].scroll, scrollBar->getMax()));
        }
    }

    void TerminalPanel::rebuildTabs() {
        if (tabBar == nullptr) {
            return;
        }
        fittingTabs = true;
        clearTooltips(tabTooltips);
        tabBar->removeAllTabs();
        for (auto i = std::size_t{0}; i < terminals.size(); i++) {
            const auto closeMark = options.createIconButton("x.svg");
            closeMark->setConsumeMouseEvent(true);
            auto &terminal = terminals[i];
            terminal.labelText = tabLabelText(i, tabLabelChars);
            const auto label = std::make_shared<ui::Text>(terminal.labelText);
            const auto index = tabBar->addTab(label, "", nullptr, closeMark);
            tabTooltips.push_back(tooltips.watch(closeMark, _T("hint_terminal_close"), true, true));
            const auto &row = tabBar->getTabs()[index].row;
            const auto requestClose = [this, id = terminal.id] {
                const auto target = std::ranges::find(terminals, id, &Terminal::id);
                if (target != terminals.end()) {
                    closeTerminal(static_cast<std::int32_t>(target - terminals.begin()));
                    if (isVisible()) {
                        setFocus();
                    }
                }
            };
            row->subscribe(ui::UIEvent::OnMouseDown, row->id, [requestClose](const auto &event) {
                if (event.payload.button == MouseButton::middle) {
                    requestClose();
                }
            });
            closeMark->subscribe(ui::UIEvent::OnClick, closeMark->id, [requestClose](const auto &) { requestClose(); });
        }
        if (!terminals.empty()) {
            tabBar->select(static_cast<std::int32_t>(current), false);
        }
        fittingTabs = false;
    }

    std::string TerminalPanel::tabLabelText(
        const std::size_t index,
        const std::size_t characterLimit) const {
        const auto number = std::to_string(index + 1);
        if (number.size() + 4 >= characterLimit) {
            return number;
        }
        const auto title = shortenTitle(terminals[index].title, characterLimit - number.size() - 1);
        return title.empty() ? number : number + " " + title;
    }

    void TerminalPanel::fitTabs() {
        if (fittingTabs || tabBar == nullptr || terminals.empty() || tabBar->getWidth() <= 0.0f) {
            return;
        }
        const auto font = getFont();
        if (font == nullptr) {
            return;
        }
        auto labelBudget = tabBar->getWidth() - tabBar->getContentWidth();
        for (const auto &tab : tabBar->getTabs()) {
            labelBudget += tab.label->getRequestedWidth();
        }

        const auto scale = getFontScale();
        const auto aspect = getAspectRatio();
        auto limit = TERMINAL_MAX_TAB_LABEL;
        for (; limit > TERMINAL_MIN_TAB_LABEL; --limit) {
            auto width = 0.0f;
            for (std::size_t i = 0; i < terminals.size(); ++i) {
                width += font->getSize(tabLabelText(i, limit), scale).x / aspect;
            }
            if (width <= labelBudget) {
                break;
            }
        }
        tabLabelChars = limit;
        for (std::size_t i = 0; i < terminals.size(); ++i) {
            if (tabLabelText(i, limit) != terminals[i].labelText) {
                rebuildTabs();
                return;
            }
        }
    }

    void TerminalPanel::connectSession(const std::shared_ptr<TerminalSession> &session) {
        if (session == nullptr) {
            return;
        }
        session->setOnOutput([this, weak = std::weak_ptr{shared_from_this()}, source = std::weak_ptr{session}] {
            const auto owner = weak.lock();
            if (!owner || !isAttached()) {
                return;
            }
            const auto locked = source.lock();
            if (locked != nullptr) {
                outputReceived(locked);
            }
        });
    }

    bool TerminalPanel::restart(const std::size_t index) {
        if (index >= terminals.size()) {
            return false;
        }
        auto &terminal = terminals[index];
        terminal.exitReported = false;
        if (index == current) {
            clearSelection();
        }
        const auto directory = workingDirectory(terminal);
        const bool started = terminal.session->restart(directory, columns, rows);
        if (!started) {
            reportStartFailure(*terminal.session);
        }
        terminal.title.clear();
        fitTabs();
        if (index == current) {
            updateScrollBar(true);
        }
        refresh();
        return started;
    }

    std::string TerminalPanel::lineText(
        const TerminalLine &line,
        const std::size_t from,
        const std::size_t to) {
        std::string text;
        for (auto column = from; column < to; ++column) {
            appendUtf8(text, line[column].character);
        }
        while (!text.empty() && text.back() == ' ') {
            text.pop_back();
        }
        return text;
    }

    void TerminalPanel::clearTerminal() {
        if (session == nullptr) {
            return;
        }
        clearSelection();
        session->getEmulator().clearDisplayAndScrollback();
        updateScrollBar(true);
        refresh();
    }

    void TerminalPanel::updateMetrics() {
        if (!isAttached() || terminalArea == nullptr) {
            return;
        }
        const auto font = getFont();
        if (font == nullptr) {
            return;
        }
        const auto scale = getFontScale();
        lineHeight = font->getSize("Ag", scale).y;
        charWidth = font->getWidth('M', scale) / getAspectRatio();
        gridRect = terminalArea->getRect();
        if ((lineHeight <= 0.0f) || (charWidth <= 0.0f) || (gridRect.width <= 0.0f) || (gridRect.height <= 0.0f)) {
            return;
        }
        columns = std::max(std::size_t{1}, static_cast<std::size_t>(gridRect.width / charWidth));
        rows = std::max(std::size_t{1}, static_cast<std::size_t>(gridRect.height / lineHeight));
        for (const auto &terminal : terminals) {
            terminal.session->resize(columns, rows);
        }
        scheduleStart();
    }

    void TerminalPanel::scheduleStart() {
        if (options.externalSession || startScheduled || !isVisible() || gridRect.width <= 0.0f ||
            gridRect.height <= 0.0f) {
            return;
        }
        const auto pending = std::ranges::any_of(terminals, [](const Terminal &terminal) {
            return !terminal.session->hasStarted();
        });
        if (!pending) {
            return;
        }
        startScheduled = true;
        ctx().defer.push([this, weak = weak_from_this(), area = std::weak_ptr{terminalArea}] {
            const auto owner = weak.lock();
            const auto attachedArea = area.lock();
            if (!owner || !attachedArea || terminalArea != attachedArea) {
                return;
            }
            startScheduled = false;
            if (!isVisible()) {
                return;
            }
            for (const auto &terminal : terminals) {
                if (terminal.session->hasStarted()) {
                    continue;
                }
                const auto directory = workingDirectory(terminal);
                if (!terminal.session->start(directory, columns, rows)) {
                    reportStartFailure(*terminal.session);
                }
            }
            updateScrollBar(isAtBottom());
            refresh();
        });
    }

    void TerminalPanel::onResize() {
        const auto atBottom = isAtBottom();
        updateMetrics();
        fitTabs();
        updateScrollBar(atBottom);
    }

    void TerminalPanel::onMove() {
        if (terminalArea != nullptr) {
            gridRect = terminalArea->getRect();
        }
    }

    void TerminalPanel::onGotFocus() { refresh(); }

    void TerminalPanel::onLostFocus() {
        selecting = false;
        refresh();
    }

    void TerminalPanel::outputReceived(const std::shared_ptr<TerminalSession> &source) {
        const auto it = std::ranges::find(terminals, source, &Terminal::session);
        if (it == terminals.end()) {
            return;
        }
        if (!source->isRunning() && !it->exitReported) {
            it->exitReported = true;
            source->getEmulator().write("\r\n\x1b[0m" + _T("terminal_exited") + "\r\n");
        }
        const auto &title = source->getEmulator().getTitle();
        if (title != it->title) {
            it->title = title;
            fitTabs();
        }
        if (!isVisible() && onHiddenOutput) {
            onHiddenOutput();
        }
        if (source != session || outputRefreshScheduled) {
            return;
        }
        outputRefreshScheduled = true;
        ctx().defer.push([this, weak = weak_from_this(), area = std::weak_ptr{terminalArea}] {
            const auto owner = weak.lock();
            const auto attachedArea = area.lock();
            if (!owner || !attachedArea || terminalArea != attachedArea) {
                return;
            }
            outputRefreshScheduled = false;
            updateScrollBar(isAtBottom());
            if (isVisible()) {
                refresh();
            }
        });
    }

    void TerminalPanel::updateScrollBar(const bool toBottom) const {
        if (scrollBar == nullptr) {
            return;
        }
        if (session == nullptr) {
            scrollBar->setMax(0.0f);
            scrollBar->setValue(0.0f);
            return;
        }
        const auto total = session->getEmulator().getTotalLines();
        const auto hidden = total > rows ? total - rows : 0;
        scrollBar->setMax(static_cast<float>(hidden));
        if (toBottom) {
            scrollBar->setValue(static_cast<float>(hidden));
        }
    }

    std::size_t TerminalPanel::firstDisplayedLine() const {
        if (session == nullptr) {
            return 0;
        }
        const auto total = session->getEmulator().getTotalLines();
        const auto hidden = total > rows ? total - rows : 0;
        if (scrollBar == nullptr) {
            return hidden;
        }
        const auto value = scrollBar->getValue();
        return std::min(hidden, static_cast<std::size_t>(std::max<long>(0, std::lround(value))));
    }

    bool TerminalPanel::isAtBottom() const {
        return (scrollBar == nullptr) || (scrollBar->getValue() >= scrollBar->getMax());
    }

    void TerminalPanel::send(const std::string &text) const {
        if ((session == nullptr) || text.empty()) {
            return;
        }
        session->write(text);
    }

    bool TerminalPanel::onTextInput(const std::string &text) {
        if (getNativeWindow().getInputModifiers().ctrl) {
            return false;
        }
        if ((session == nullptr) || !session->isRunning()) {
            return false;
        }
        send(text);
        clearSelection();
        return true;
    }

    bool TerminalPanel::onShortcutKey(
        const Key &input,
        const Widget &focusedWidget) {
        if (tabBar && options.newTabShortcut && options.newTabShortcut->matches(input)) {
            addTerminal();
            return true;
        }
        const auto step = options.tabNavigationStep ? options.tabNavigationStep(input) : 0;
        if (step != 0) {
            if (tabBar && tabBar->getCount() > 1) {
                const auto count = tabBar->getCount();
                const auto index = (tabBar->getSelected() + count + step) % count;
                tabBar->select(index, false);
                showTerminal(static_cast<std::size_t>(index));
            }
            return true;
        }
        if (&focusedWidget != this) {
            return false;
        }
        const auto key = input.code;
        const auto ctrl = input.modifiers.ctrl;
        const auto shift = input.modifiers.shift;
        const auto alt = input.modifiers.alt;
        if ((ctrl || shift) && (key == KeyCode::left || key == KeyCode::right) && session != nullptr &&
            session->isRunning()) {
            const auto modifier = 1 + static_cast<int>(shift) + 2 * static_cast<int>(alt) + 4 * static_cast<int>(ctrl);
            send("\x1b[1;" + std::to_string(modifier) + (key == KeyCode::left ? "D" : "C"));
            clearSelection();
            return true;
        }
        const auto symbol = input.symbol >= U'A' && input.symbol <= U'Z' ? input.symbol + (U'a' - U'A') : input.symbol;
        if (ctrl && shift && (symbol == U'c' || key == KeyCode::c)) {
            copySelection();
            return true;
        }
        if (ctrl && shift && (symbol == U'v' || key == KeyCode::v)) {
            pasteClipboard();
            return true;
        }
        if ((session == nullptr) || !session->isRunning()) {
            if (ctrl && (key == KeyCode::enter)) {
                restart(current);
                return true;
            }
            return !ctrl && !alt;
        }

        if (shift && ((key == KeyCode::pageUp) || (key == KeyCode::pageDown)) &&
            !session->getEmulator().isAlternateScreen() && (scrollBar != nullptr)) {
            const auto page = static_cast<float>(rows);
            scrollBar->setValue(scrollBar->getValue() + (key == KeyCode::pageUp ? -page : page));
            return true;
        }

        const auto prefix = std::string{alt ? "\x1b" : ""};
        if (const auto sequence = KEY_SEQUENCES.find(key); sequence != KEY_SEQUENCES.end()) {
            const auto &codes = sequence->second;
            send(prefix + (session->getEmulator().isApplicationCursorKeys() ? codes.application : codes.normal));
            clearSelection();
            return true;
        }

        if (ctrl) {
            if (symbol >= U'a' && symbol <= U'z') {
                send(prefix + std::string(1, static_cast<char>(symbol - U'a' + 1)));
                clearSelection();
                return true;
            }
            switch (symbol) {
            case U' ':
                send(std::string(1, '\0'));
                return true;
            case U'[':
                send("\x1b");
                return true;
            case U'\\':
                send("\x1c");
                return true;
            case U']':
                send("\x1d");
                return true;
            default:
                break;
            }
            return true;
        }

        switch (key) {
        case KeyCode::enter:
        case KeyCode::keypadEnter:
            send(prefix + "\r");
            break;
        case KeyCode::tab:
            send(shift ? "\x1b[Z" : "\t");
            break;
        case KeyCode::backspace:
            send(prefix + "\x7f");
            break;
        case KeyCode::escape:
            send("\x1b");
            break;
        default:
            return !alt;
        }
        clearSelection();
        return true;
    }

    void TerminalPanel::clearSelection() {
        if (!hasSelection) {
            return;
        }
        hasSelection = false;
        selecting = false;
        refresh();
    }

    TerminalPanel::Position TerminalPanel::positionAt(
        const float x,
        const float y) const {
        if ((lineHeight <= 0.0f) || (charWidth <= 0.0f)) {
            return {};
        }
        const auto first = firstDisplayedLine();
        const auto fromBottom = (gridRect.y + gridRect.height - y) / lineHeight;
        const auto row = static_cast<std::size_t>(
            std::clamp(static_cast<double>(fromBottom), 0.0, static_cast<double>(rows - 1)));
        const auto column = static_cast<std::size_t>(
            std::clamp(static_cast<double>((x - gridRect.x) / charWidth), 0.0, static_cast<double>(columns)));
        return {first + row, column};
    }

    bool TerminalPanel::isSelected(
        const std::size_t line,
        const std::size_t column) const {
        if (!hasSelection) {
            return false;
        }
        const auto start = std::min(selectionAnchor, selectionCaret);
        const auto end = std::max(selectionAnchor, selectionCaret);
        if ((line < start.line) || (line > end.line)) {
            return false;
        }
        const auto from = line == start.line ? start.column : std::size_t{0};
        const auto to = line == end.line ? end.column : columns;
        return (column >= from) && (column < to);
    }

    std::string TerminalPanel::getSelectedText() const {
        if (!hasSelection || (session == nullptr)) {
            return {};
        }
        const auto &emulator = session->getEmulator();
        const auto start = std::min(selectionAnchor, selectionCaret);
        const auto end = std::max(selectionAnchor, selectionCaret);
        auto text = std::string{};
        for (auto line = start.line; (line <= end.line) && (line < emulator.getTotalLines()); line++) {
            const auto &cells = emulator.getLine(line);
            const auto from = line == start.line ? start.column : std::size_t{0};
            const auto to = std::min(line == end.line ? end.column : cells.size(), cells.size());
            text += lineText(cells, from, to);
            if (line < end.line) {
                text += '\n';
            }
        }
        return text;
    }

    void TerminalPanel::copySelection() const {
        const auto text = getSelectedText();
        if (!text.empty()) {
            getNativeWindow().setClipboardText(text);
        }
    }

    void TerminalPanel::pasteClipboard() const {
        if (session == nullptr) {
            return;
        }
        getNativeWindow().requestClipboardText(
            [target = weak_from_this(), original = std::weak_ptr{session}](std::string text) {
                const auto panel = std::static_pointer_cast<const TerminalPanel>(target.lock());
                const auto terminal = original.lock();
                if (panel && terminal && panel->session == terminal) {
                    terminal->paste(text);
                }
            });
    }

    bool TerminalPanel::reportMouse(
        const MouseButton button,
        const float x,
        const float y,
        const bool pressed) const {
        int code;
        switch (button) {
        case MouseButton::left:
            code = 0;
            break;
        case MouseButton::middle:
            code = 1;
            break;
        case MouseButton::right:
            code = 2;
            break;
        case MouseButton::wheel:
            code = pressed ? 65 : 64;
            break;
        default:
            return false;
        }

        return sendMouseReport(code, x, y, !pressed && button != MouseButton::wheel);
    }

    bool TerminalPanel::sendMouseReport(
        const int code,
        const float x,
        const float y,
        const bool released) const {
        if (!isEnabled() || !isVisible() || !gridRect.contains(x, y) || session == nullptr || !session->isRunning() ||
            !session->getEmulator().isMouseTracking()) {
            return false;
        }
        const auto position = positionAt(x, y);
        const auto column = std::min(position.column + 1, columns);
        const auto row = position.line - firstDisplayedLine() + 1;
        const auto modifiers = getNativeWindow().getInputModifiers();
        const auto modifierBits = 4 * static_cast<int>(modifiers.shift) + 8 * static_cast<int>(modifiers.alt) +
                                  16 * static_cast<int>(modifiers.ctrl);
        if (session->getEmulator().isSgrMouseEncoding()) {
            send(
                "\x1b[<" + std::to_string(code + modifierBits) + ";" + std::to_string(column) + ";" +
                std::to_string(row) + (released ? "m" : "M"));
        } else if (column <= 223 && row <= 223) {
            std::string report{"\x1b[M"};
            report += static_cast<char>(32 + (released ? 3 : code) + modifierBits);
            report += static_cast<char>(32 + column);
            report += static_cast<char>(32 + row);
            send(report);
        }
        return true;
    }

    bool TerminalPanel::scrollWithWheel(
        const MouseButton button,
        const float x,
        const float y,
        const float notches) const {
        if ((button != MouseButton::wheel) || (scrollBar == nullptr)) {
            return false;
        }
        if (!isVisible() || !getRect().contains(x, y)) {
            return false;
        }
        scrollBar->setValue(scrollBar->getValue() + notches * TERMINAL_WHEEL_LINES);
        return true;
    }

    bool TerminalPanel::onMouseDown(
        const MouseButton button,
        const float x,
        const float y) {
        const auto localSelection = button == MouseButton::left && getNativeWindow().getInputModifiers().shift;
        if ((!localSelection && reportMouse(button, x, y, true)) || scrollWithWheel(button, x, y, 1.0f)) {
            return true;
        }
        if ((button != MouseButton::left) || !isEnabled() || !isVisible()) {
            return false;
        }
        if (!gridRect.contains(x, y)) {
            return false;
        }
        selectionAnchor = positionAt(x, y);
        selectionCaret = selectionAnchor;
        hasSelection = false;
        selecting = true;
        refresh();
        return true;
    }

    bool TerminalPanel::onMouseUp(
        const MouseButton button,
        const float x,
        const float y) {
        if (button == MouseButton::left && selecting) {
            selecting = false;
            return true;
        }
        return reportMouse(button, x, y, false) || scrollWithWheel(button, x, y, -1.0f);
    }

    bool TerminalPanel::onMouseMove(
        const std::uint32_t buttonsState,
        const float x,
        const float y) {
        if (buttonsState == 0 && session != nullptr && session->getEmulator().isMouseHoverTracking()) {
            return sendMouseReport(32 + 3, x, y, false);
        }
        if (selecting && (buttonsState & static_cast<std::uint32_t>(MouseButton::left))) {
            selectionCaret = positionAt(x, y);
            hasSelection = selectionCaret != selectionAnchor;
            refresh();
            return true;
        }
        return false;
    }

    Color TerminalPanel::resolve(
        const TerminalColor &color,
        const bool background,
        const std::uint8_t attributes) const {
        switch (color.kind) {
        case TerminalColor::Kind::INDEXED: {
            auto index = color.index;
            if (!background && (index < 8) && ((attributes & TERM_ATTRIBUTE_BOLD) != 0)) {
                index += 8;
            }
            return terminalPaletteColor(index);
        }
        case TerminalColor::Kind::RGB:
            return terminalRgbColor(color.red, color.green, color.blue);
        default:
            return background ? terminalStyle.background : terminalStyle.foreground;
        }
    }

    void TerminalPanel::draw(
        ui::UIResource &,
        Vector2DRenderer &renderer,
        const bool before) const {
        if (!before || gridRect.width <= 0.0f || gridRect.height <= 0.0f) {
            return;
        }
        renderer.setPenColor(terminalStyle.background);
        renderer.drawRect(gridRect);

        const auto font = getFont();
        if (session == nullptr || font == nullptr || lineHeight <= 0.0f || charWidth <= 0.0f) {
            return;
        }
        const auto scale = getFontScale();
        const auto &emulator = session->getEmulator();
        const auto total = emulator.getTotalLines();
        const auto first = firstDisplayedLine();
        const auto displayed = std::min(rows, total - std::min(first, total));

        const auto lineY = [this](const std::size_t row) {
            return gridRect.y + gridRect.height - static_cast<float>(row + 1) * lineHeight;
        };
        const auto columnX = [this](const std::size_t column) {
            return gridRect.x + static_cast<float>(column) * charWidth;
        };
        const auto fill = [&renderer, this](const Rect &area) {
            auto clipped = Rect{};
            clipped.intersect(area, gridRect);
            if ((clipped.width > 0.0f) && (clipped.height > 0.0f)) {
                renderer.drawRect(clipped);
            }
        };

        for (auto row = std::size_t{0}; row < displayed; row++) {
            const auto index = first + row;
            const auto &cells = emulator.getLine(index);
            const auto y = lineY(row);
            const auto count = std::min(columns, cells.size());

            auto start = std::size_t{0};
            while (start < count) {
                auto end = start + 1;
                while ((end < count) && cells[end].sameStyle(cells[start]) &&
                       (isSelected(index, end) == isSelected(index, start))) {
                    end++;
                }
                const auto &cell = cells[start];
                const auto selected = isSelected(index, start);
                const auto inverse = (cell.attributes & TERM_ATTRIBUTE_INVERSE) != 0;
                auto foreground = resolve(cell.foreground, false, cell.attributes);
                auto background = resolve(cell.background, true, cell.attributes);
                if (inverse) {
                    std::swap(foreground, background);
                }
                const auto width = static_cast<float>(end - start) * charWidth;

                if (selected) {
                    renderer.setPenColor(terminalStyle.selection);
                    fill({columnX(start), y, width, lineHeight});
                } else if (inverse || (cell.background.kind != TerminalColor::Kind::DEFAULT)) {
                    renderer.setPenColor(background);
                    fill({columnX(start), y, width, lineHeight});
                }

                if ((cell.attributes & TERM_ATTRIBUTE_HIDDEN) == 0) {
                    auto text = std::string{};
                    for (auto column = start; column < end; column++) {
                        appendUtf8(text, cells[column].character);
                    }
                    if (text.find_first_not_of(' ') != std::string::npos) {
                        if ((cell.attributes & TERM_ATTRIBUTE_DIM) != 0) {
                            foreground = {
                                static_cast<float>(foreground.r) * TERMINAL_DIM_OPACITY,
                                static_cast<float>(foreground.g) * TERMINAL_DIM_OPACITY,
                                static_cast<float>(foreground.b) * TERMINAL_DIM_OPACITY,
                                static_cast<float>(foreground.a)};
                        }
                        renderer.setPenColor(foreground);
                        renderer.drawText(text, *font, scale, columnX(start), y, gridRect, TextDirection::LTR);
                    }
                    if ((cell.attributes & TERM_ATTRIBUTE_UNDERLINE) != 0) {
                        renderer.setPenColor(foreground);
                        fill({columnX(start), y, width, lineHeight * TERMINAL_MARK_THICKNESS});
                    }
                    if ((cell.attributes & TERM_ATTRIBUTE_STRIKE) != 0) {
                        renderer.setPenColor(foreground);
                        fill(
                            {columnX(start),
                             y + lineHeight * TERMINAL_STRIKE_OFFSET,
                             width,
                             lineHeight * TERMINAL_MARK_THICKNESS});
                    }
                }
                start = end;
            }
        }

        if (emulator.isCursorVisible() && session->isRunning()) {
            const auto line = emulator.getCursorLine();
            if ((line >= first) && (line < (first + displayed))) {
                renderer.setPenColor(terminalStyle.cursor);
                const auto row = line - first;
                const auto column = std::min(emulator.getCursorColumn(), columns - 1);
                if (isFocused()) {
                    fill({columnX(column), lineY(row), charWidth, lineHeight});
                    const auto &cells = emulator.getLine(line);
                    if (column < cells.size()) {
                        auto text = std::string{};
                        appendUtf8(text, cells[column].character);
                        if (text != " ") {
                            renderer.setPenColor(terminalStyle.background);
                            renderer.drawText(
                                text,
                                *font,
                                scale,
                                columnX(column),
                                lineY(row),
                                gridRect,
                                TextDirection::LTR);
                        }
                    }
                } else {
                    const auto thickness = std::max(
                        TERMINAL_MIN_CURSOR_THICKNESS,
                        lineHeight * TERMINAL_MARK_THICKNESS);
                    fill({columnX(column), lineY(row), charWidth, thickness});
                }
            }
        }
    }

}
