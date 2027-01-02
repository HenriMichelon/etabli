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

module etabli.edit.sources.debug_panel;

import std;
import etabli.context;
import etabli.edit.events;
import etabli.edit.project_preferences;
import etabli.edit.sources.debug_actions;
import etabli.edit.sources.debug_session;
import etabli.edit.sources.lsp_types;
import etabli.edit.term.session;
import etabli.edit.ui.panel.terminal;
import etabli.edit.ui.theme;
import etabli.edit.ui.widgets;
import etabli.event_manager;
import etabli.locale;
import etabli.log;
import etabli.native_window;
import etabli.signal_manager;
import etabli.timer;
import etabli.timers;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.drop_down_list;
import etabli.ui.event;
import etabli.ui.icon_svg;
import etabli.ui.list;
import etabli.ui.list_box;
import etabli.ui.tab_container;
import etabli.ui.text;
import etabli.ui.tooltip;
import etabli.ui.tree_view;
import etabli.window_event;

namespace etabli::edit {
    using namespace etabli::ui;

    DebugPanel::DebugPanel(
        const Theme &theme,
        ui::TooltipManager &tooltips,
        const std::filesystem::path &projectDirectory,
        ProjectPreferences &preferences,
        std::function<void()> startSelectedTarget)
        : theme{theme},
          tooltips{tooltips},
          projectDirectory{projectDirectory.lexically_normal()},
          preferences{preferences},
          startSelectedTarget{std::move(startSelectedTarget)} {}

    std::shared_ptr<Button> DebugPanel::addButton(
        Widget &parent,
        const char *icon,
        const char *label,
        std::function<void()> callback) {
        const auto button = Widgets{theme}.addIconButton(parent, std::string{icon} + ".svg", Alignment::LEFTCENTER);
        tooltips.add(button, _T(label), false);
        subscribe(UIEvent::OnClick, button->id, [callback = std::move(callback)](const auto &) { callback(); });
        return button;
    }

    void DebugPanel::setProjectActive(bool active) {
        if (projectActive == active) {
            return;
        }
        projectActive = active;
        breakpointKeyPressed = false;
        if (isAttached()) {
            ctx().events.pushFrom(getNativeWindow().id, DEBUG_SOURCE_CHANGED);
        }
    }

    void DebugPanel::onAttach() {
        const Widgets widgets{theme};
        const auto toolbar = widgets.addPanelToolbar(*this, true);
        constexpr std::array labels{
            "debug_start",
            "debug_resume",
            "debug_pause",
            "debug_stop",
            "debug_step_into",
            "debug_step_over",
            "debug_step_out"};
        constexpr std::array icons{"bug", "play", "pause", "square", "step-into", "step-over", "step-out"};
        for (std::size_t index = 0; index < labels.size(); ++index) {
            controls[index] = addButton(*toolbar, icons[index], labels[index], [this, index] {
                runAction(static_cast<Action>(index));
            });
        }
        stateLabel = toolbar->create<Text>(Alignment::RIGHT, _T("debug_terminated"));

        const auto tabs = widgets.addPanelTabs(*this);
        const auto addTab = [&](const char *icon, const char *label, const std::shared_ptr<Widget> &content) {
            const auto tab = widgets.createIcon(std::string{icon} + ".svg");
            tabs->addTab(tab, content);
            tooltips.add(tab, _T(label), false);
        };
        const auto stackPage = std::make_shared<Widget>();
        addTab("list-checks", "debug_stack", stackPage);
        const auto stackBar = widgets.addPanelToolbar(*stackPage, true);
        addButton(*stackBar, "copy", "debug_copy", [this] { copyFrames(); });
        threadList = stackBar->create<DropDownList>(Alignment::FILL);
        threadList->setPlaceHolder(_T("debug_no_threads"));
        stackList = stackPage->create<ListBox>(Alignment::FILL);
        subscribe(UIEvent::OnSelectItem, threadList->id, [this](const auto &) {
            const auto index = threadList->getSelectedIndex();
            if (session && session->isStopped() && index >= 0 && static_cast<std::size_t>(index) < threads.size() &&
                !threads[index].current) {
                setVariables({});
                session->selectThread(threads[index].id);
            }
        });
        subscribe(UIEvent::OnSelectItem, stackList->id, [this](const auto &event) {
            const auto &item = event.payload.item;
            if (!session || !session->isStopped() || !item || item != stackList->getSelectedItem()) {
                return;
            }
            if (const auto *frame = std::any_cast<DebugSession::Frame>(&item->getUserData())) {
                setVariables({});
                session->selectFrame(frame->index);
            }
        });

        const auto variablesPage = std::make_shared<Widget>();
        addTab("dependencies", "debug_variables", variablesPage);
        const auto variablesBar = widgets.addPanelToolbar(*variablesPage, true);
        addButton(*variablesBar, "copy", "debug_copy", [this] { copyVariables(); });
        variableTree = variablesPage->create<TreeView>(Alignment::FILL);
        subscribe(UIEvent::OnShow, variableTree->id, [this](const auto &) { rebuildVariables(); });
        subscribe(UIEvent::OnExpandItem, variableTree->id, [this](const auto &event) {
            if (event.payload.expanded) {
                expandVariable(std::dynamic_pointer_cast<TreeView::Item>(event.payload.item));
            }
        });

        outputList = std::make_shared<ListBox>();
        addTab("logs", "debug_output", outputList);
        terminal = std::make_shared<TerminalPanel>(theme, tooltips, true);
        addTab("terminal", "debug_console", terminal);

        const auto breakpointPage = std::make_shared<Widget>();
        addTab("dot", "debug_breakpoints", breakpointPage);
        const auto breakpointBar = widgets.addPanelToolbar(*breakpointPage, true);
        addButton(*breakpointBar, "trash", "debug_remove_breakpoint", [this] {
            if (const auto item = breakpointList->getSelectedItem(); item && item->getUserData().has_value()) {
                setBreakpoint(item->getUserData<DebugBreakpoint>(), false);
            }
        });
        addButton(*breakpointBar, "broom", "debug_clear_breakpoints", [this] { clearBreakpoints(); });
        breakpointList = breakpointPage->create<ListBox>(Alignment::FILL);
        subscribe(UIEvent::OnSelectItem, breakpointList->id, [this](const auto &event) {
            if (const auto &item = event.payload.item; item && item == breakpointList->getSelectedItem()) {
                if (const auto *location = std::any_cast<DebugBreakpoint>(&item->getUserData())) {
                    openSource(location->file, location->line);
                }
            }
        });
        const auto windowId = getNativeWindow().id;
        subscribe(QUERY_DEBUG_SOURCE, [this, windowId](const auto &signal) {
            const auto &query = signal.payload;
            if (!projectActive || query.windowId != windowId) {
                return;
            }
            const auto file = query.file.lexically_normal();
            const auto relative = file.lexically_relative(projectDirectory);
            if (relative.empty() || *relative.begin() == "..") {
                return;
            }
            query.markers.enabled = true;
            if (const auto points = breakpoints.find(file); points != breakpoints.end()) {
                query.markers.breakpoints = points->second;
            }
            if (executionLocation && executionLocation->file == file) {
                query.markers.executionLine = executionLocation->line;
            }
        });
        subscribe(KeyEvent::GLOBAL_SHORTCUT, [this, windowId](const auto &signal) {
            const auto &input = signal.payload;
            const auto &modifiers = input.key.modifiers;
            if (!projectActive || input.windowId != windowId || input.handled || input.key.code != KeyCode::f9 ||
                modifiers.ctrl || modifiers.alt || modifiers.shift || modifiers.super) {
                return;
            }
            input.handled = true;
            if (!std::exchange(breakpointKeyPressed, true)) {
                toggleBreakpointAtCaret();
            }
        });
        subscribe(KeyEvent::KEY_RELEASED, [this, windowId](const auto &event) {
            if (event.windowId == windowId && event.payload.code == KeyCode::f9) {
                breakpointKeyPressed = false;
            }
        });
        subscribe(TOGGLE_DEBUG_BREAKPOINT, [this, windowId](const auto &event) {
            if (!projectActive || event.windowId != windowId) {
                return;
            }
            const auto &location = event.payload;
            const auto relative = location.file.lexically_relative(projectDirectory);
            if (!location.line || relative.empty() || *relative.begin() == "..") {
                return;
            }
            const auto file = breakpoints.find(location.file);
            setBreakpoint(location, file == breakpoints.end() || !file->second.contains(location.line));
        });
        setState(DebugSession::State::TERMINATED);
        setThreads({});
        setFrames({});
        setVariables({});
        loadBreakpoints();
    }

    void DebugPanel::onDetach() {
        breakpointKeyPressed = false;
        if (timer) {
            timer->stop();
        }
        timer.reset();
        ++variablesRevision;
        session.reset();
        variables.reset();
        variablesDirty = true;
        outputLine.reset();
        outputLineComplete = true;
    }

    void DebugPanel::runAction(const Action action) {
        if (action == Action::START) {
            startSelectedTarget();
            return;
        }
        if (!session || state == DebugSession::State::TERMINATED) {
            return;
        }
        switch (action) {
        case Action::START:
            break;
        case Action::RESUME:
            if (session->isStopped()) {
                session->resume();
            }
            break;
        case Action::PAUSE:
            if (state == DebugSession::State::RUNNING) {
                session->pause();
            }
            break;
        case Action::STOP:
            session->stop();
            break;
        case Action::STEP_INTO:
            if (session->isStopped()) {
                session->stepInto();
            }
            break;
        case Action::STEP_OVER:
            if (session->isStopped()) {
                session->stepOver();
            }
            break;
        case Action::STEP_OUT:
            if (session->isStopped()) {
                session->stepOut();
            }
            break;
        }
    }

    void DebugPanel::start(
        const std::filesystem::path &directory,
        const std::function<std::unique_ptr<DebugSession>()> &createSession) {
        if (state != DebugSession::State::TERMINATED) {
            return;
        }
        reset();
        this->directory = directory;
        try {
            session = createSession();
            setState(DebugSession::State::STARTING);
            session->setOnState([this](const auto value) { setState(value); });
            session->setOnLocation([this](const auto &file, const auto line) { openSource(file, line); });
            session->setOnExecutionLocation(
                [this](const auto &file, const auto line) { setExecutionLocation(file, line); });
            session->setOnThreads([this](const auto &value) { setThreads(value); });
            session->setOnStack([this](const auto &value) { setFrames(value); });
            session->setOnVariables([this](const auto &value) { setVariables(value); });

            auto locations = std::vector<DebugSession::Breakpoint>{};
            for (const auto &[file, lines] : breakpoints) {
                for (const auto line : lines) {
                    locations.push_back({file, line});
                }
            }
            session->launch(locations);
            terminal->displaySession(session->getTerminalSession());
            poll();
        } catch (const std::exception &error) {
            reset();
            const auto reason = std::string{error.what()};
            ctx().events.pushFrom(
                getNativeWindow().id,
                LOG_MESSAGE,
                {LogLevel::ERROR, std::vformat(_T("debug_launch_failed"), std::make_format_args(reason))});
        }
    }

    void DebugPanel::reset() {
        if (timer) {
            timer->stop();
        }
        timer.reset();
        terminal->displaySession(nullptr);
        session.reset();
        setState(DebugSession::State::TERMINATED);
        setThreads({});
        setFrames({});
        setVariables({});
        outputList->removeAllItems();
        outputLine.reset();
        outputLineComplete = true;
    }

    void DebugPanel::poll() {
        const auto data = session->readOutput();
        auto stream = std::istringstream{data};
        for (auto line = std::string{}; std::getline(stream, line);) {
            if (outputLineComplete) {
                outputLine = std::make_shared<Text>(line);
                outputList->addItem(outputLine);
                constexpr auto historyLimit = 2000;
                if (outputList->getCount() > historyLimit) {
                    outputList->removeItem(0);
                }
            } else {
                outputLine->setText(outputLine->getText() + line);
            }
            outputLineComplete = !stream.eof();
        }
        if (state != DebugSession::State::TERMINATED || !data.empty()) {
            timer = ctx().timers.create(Theme::DEBUG_POLL_INTERVAL, [this] { poll(); });
        }
    }

    void DebugPanel::setState(const DebugSession::State next) {
        state = next;
        if (state == DebugSession::State::RUNNING) {
            ++variablesRevision;
        }
        if (state != DebugSession::State::STOPPED && executionLocation) {
            executionLocation.reset();
            ctx().events.pushFrom(getNativeWindow().id, DEBUG_SOURCE_CHANGED);
        }
        constexpr std::array labels{"debug_starting", "debug_running", "debug_stopped", "debug_terminated"};
        stateLabel->setText(_T(labels[static_cast<std::size_t>(state)]));
        const auto stopped = state == DebugSession::State::STOPPED;
        controls[0]->setEnabled(state == DebugSession::State::TERMINATED);
        controls[1]->setEnabled(stopped);
        controls[2]->setEnabled(state == DebugSession::State::RUNNING);
        controls[3]->setEnabled(state != DebugSession::State::TERMINATED);
        for (std::size_t index = 4; index < controls.size(); ++index) {
            controls[index]->setEnabled(stopped);
        }
    }

    void DebugPanel::setExecutionLocation(
        const std::filesystem::path &file,
        const std::size_t line) {
        if (file.empty() || !line) {
            return;
        }
        const auto path = ((directory.empty() ? projectDirectory : directory) / file).lexically_normal();
        if (executionLocation && executionLocation->file == path && executionLocation->line == line) {
            return;
        }
        executionLocation = DebugBreakpoint{path, line};
        ctx().events.pushFrom(getNativeWindow().id, DEBUG_SOURCE_CHANGED);
        openSource(path, line);
    }

    void DebugPanel::openSource(
        const std::filesystem::path &file,
        const std::size_t line) const {
        if (file.empty() || !line || (file.is_relative() && projectDirectory.empty())) {
            return;
        }
        const auto path = ((directory.empty() ? projectDirectory : directory) / file).lexically_normal();
        std::error_code error;
        if (!std::filesystem::is_regular_file(path, error)) {
            return;
        }
        ctx().events.pushFrom(getNativeWindow().id, NAVIGATE_SOURCE, {path, line - 1, 0});
    }

    void DebugPanel::setThreads(const std::vector<DebugSession::Thread> &value) {
        threads = value;
        auto labels = std::vector<std::string>{};
        auto selected = std::string{};
        for (const auto &thread : threads) {
            labels.push_back(thread.id + " " + thread.description);
            if (thread.current) {
                selected = labels.back();
            }
        }
        threadList->setItems(labels, selected);
    }

    void DebugPanel::setFrames(const std::vector<DebugSession::Frame> &value) {
        frames = value;
        stackList->removeAllItems();
        for (const auto &frame : frames) {
            const auto item = std::make_shared<Text>(
                std::format("#{} {} {}:{}", frame.index, frame.function, frame.file.string(), frame.line));
            item->setUserData(frame);
            stackList->addItem(item);
        }
        if (frames.empty()) {
            stackList->addItem(std::make_shared<Text>(_T("debug_no_stack")));
        }
    }

    void DebugPanel::setVariables(const Variables &value) {
        variables = std::make_shared<const Variables>(value);
        ++variablesRevision;
        variablesDirty = true;
        rebuildVariables();
    }

    void DebugPanel::rebuildVariables() {
        if (!variablesDirty || !variableTree->isVisible()) {
            return;
        }
        variablesDirty = false;
        variableTree->removeAllItems();
        if (!variables || variables->empty()) {
            variableTree->addItem(std::make_shared<Text>(_T("debug_no_variables")));
        } else {
            addVariablePage({variables, 0, variables->size()}, nullptr);
        }
    }

    void DebugPanel::addVariablePage(
        const VariablePage &page,
        const VariableRow &parent) {
        const auto count = page.end - page.first;
        if (count <= VARIABLE_PAGE_SIZE) {
            for (auto index = page.first; index < page.end; ++index) {
                const auto &variable = page.values->at(index);
                addVariable(page.values, variable, parent);
            }
            return;
        }

        auto span = VARIABLE_PAGE_SIZE;
        while ((count - 1) / span >= VARIABLE_PAGE_SIZE) {
            span *= VARIABLE_PAGE_SIZE;
        }
        for (auto first = page.first; first < page.end;) {
            const auto end = first + std::min(span, page.end - first);
            const auto firstNumber = first + 1;
            const auto label = std::make_shared<Text>(
                std::vformat(_T("debug_variable_range"), std::make_format_args(firstNumber, end)));
            const auto row = parent ? variableTree->addItem(parent, label) : variableTree->addItem(label);
            row->setUserData(VariablePage{page.values, first, end});
            variableTree->addItem(row, std::make_shared<Text>(_T("debug_expand_variables")));
            first = end;
        }
    }

    void DebugPanel::addVariable(
        const std::shared_ptr<const Variables> &values,
        const DebugSession::Variable &variable,
        const VariableRow &parent) {
        constexpr std::size_t previewLimit = 256;
        auto length = std::min(variable.value.size(), previewLimit);
        if (!variable.children.empty()) {
            length = std::min(length, variable.value.find_first_of("{("));
        }
        while (length < variable.value.size() && length > 0 &&
               (static_cast<unsigned char>(variable.value[length]) & 0xC0) == 0x80) {
            --length;
        }
        auto preview = variable.value.substr(0, length);
        if (length < variable.value.size()) {
            preview += _T("debug_value_ellipsis");
        }
        std::ranges::replace(preview, '\r', ' ');
        std::ranges::replace(preview, '\n', ' ');
        const auto label = std::make_shared<Text>(variable.name + " = " + preview);
        label->setUserData(std::shared_ptr<const DebugSession::Variable>{values, &variable});
        const auto row = parent ? variableTree->addItem(parent, label) : variableTree->addItem(label);
        if (!variable.children.empty()) {
            const auto children = std::shared_ptr<const Variables>{values, &variable.children};
            row->setUserData(VariablePage{children, 0, children->size()});
            variableTree->addItem(row, std::make_shared<Text>(_T("debug_expand_variables")));
        } else if (variable.expansion) {
            row->setUserData(VariableExpansion{*variable.expansion});
            variableTree->addItem(row, std::make_shared<Text>(_T("debug_expand_variables")));
        }
    }

    void DebugPanel::expandVariable(const VariableRow &row) {
        if (!row || !row->isAttached() || !row->expanded || row->children.empty() || variablesDirty) {
            return;
        }
        if (const auto *pending = std::any_cast<VariablePage>(&row->getUserData())) {
            const auto page = *pending;
            const auto placeholder = row->children.front();
            row->setUserData({});
            addVariablePage(page, row);
            variableTree->removeItem(placeholder);
        } else if (const auto *expansion = std::any_cast<VariableExpansion>(&row->getUserData())) {
            if (session && session->isStopped()) {
                requestVariableExpansion(row, expansion->key);
            }
        }
    }

    void DebugPanel::requestVariableExpansion(
        const VariableRow &row,
        const std::string &key) {
        const auto revision = variablesRevision;
        const auto placeholder = std::weak_ptr{row->children.front()};
        auto callback =
            [this, weakRow = std::weak_ptr{row}, placeholder, revision](std::optional<DebugSession::Variable> value) {
                const auto item = weakRow.lock();
                const auto marker = placeholder.lock();
                if (revision != variablesRevision || !item || !item->isAttached() || !marker) {
                    return;
                }
                if (!value) {
                    std::static_pointer_cast<Text>(marker->item)->setText(_T("debug_expansion_unavailable"));
                    return;
                }
                const auto values = std::make_shared<Variables>();
                values->push_back(std::move(*value));
                addVariable(values, values->front(), item);
                variableTree->removeItem(marker);
            };
        const auto requestedKey = key;
        row->setUserData({});
        session->expandVariable(requestedKey, callback);
    }

    void DebugPanel::copyFrames() const {
        auto text = std::string{};
        for (const auto &item : stackList->getItems()) {
            if (item->getUserData().has_value()) {
                text += std::static_pointer_cast<Text>(item)->getText() + "\n";
            }
        }
        if (!text.empty()) {
            getNativeWindow().setClipboardText(text);
        }
    }

    void DebugPanel::appendVariable(
        std::string &text,
        const TreeView::Item &row,
        const std::size_t depth) {
        const auto *variable = std::any_cast<std::shared_ptr<const DebugSession::Variable>>(&row.item->getUserData());
        if (variable) {
            text += std::string(depth * 2, ' ') + (*variable)->name + " = " + (*variable)->value + "\n";
        }
        const auto childDepth = depth + static_cast<std::size_t>(variable != nullptr);
        if (const auto *page = std::any_cast<VariablePage>(&row.getUserData())) {
            for (auto index = page->first; index < page->end; ++index) {
                appendVariable(text, page->values->at(index), childDepth);
            }
        } else {
            for (const auto &child : row.children) {
                appendVariable(text, *child, childDepth);
            }
        }
    }

    void DebugPanel::appendVariable(
        std::string &text,
        const DebugSession::Variable &variable,
        const std::size_t depth) {
        text += std::string(depth * 2, ' ') + variable.name + " = " + variable.value + "\n";
        for (const auto &child : variable.children) {
            appendVariable(text, child, depth + 1);
        }
    }

    void DebugPanel::copyVariables() const {
        if (variablesDirty) {
            return;
        }
        auto text = std::string{};
        for (const auto &row : variableTree->getItems()) {
            appendVariable(text, *row, 0);
        }
        if (!text.empty()) {
            getNativeWindow().setClipboardText(text);
        }
    }

    void DebugPanel::toggleBreakpointAtCaret() const {
        const auto windowId = getNativeWindow().id;
        std::optional<SymbolLocation> location;
        ctx().signals.fire(QUERY_ACTIVE_SOURCE, {windowId, location});
        if (location) {
            const auto relative = location->path.lexically_relative(projectDirectory);
            if (!relative.empty() && *relative.begin() != "..") {
                ctx().events.pushFrom(
                    windowId,
                    TOGGLE_DEBUG_BREAKPOINT,
                    {location->path.lexically_normal(), location->line + 1});
            }
        }
    }

    void DebugPanel::setBreakpoint(
        const DebugBreakpoint &location,
        const bool enabled) {
        const auto &[file, line] = location;
        if (enabled) {
            breakpoints[file].insert(line);
        } else if (const auto entry = breakpoints.find(file); entry != breakpoints.end()) {
            entry->second.erase(line);
            if (entry->second.empty()) {
                breakpoints.erase(entry);
            }
        }
        if (session && state != DebugSession::State::TERMINATED) {
            session->setBreakpoint(file, line, enabled);
        }
        preferences.saveDebugBreakpoints(projectDirectory, breakpoints);
        rebuildBreakpoints();
        ctx().events.pushFrom(getNativeWindow().id, DEBUG_SOURCE_CHANGED);
    }

    void DebugPanel::clearBreakpoints() {
        if (session && state != DebugSession::State::TERMINATED) {
            for (const auto &[file, lines] : breakpoints) {
                for (const auto line : lines) {
                    session->setBreakpoint(file, line, false);
                }
            }
        }
        breakpoints.clear();
        preferences.saveDebugBreakpoints(projectDirectory, breakpoints);
        rebuildBreakpoints();
        ctx().events.pushFrom(getNativeWindow().id, DEBUG_SOURCE_CHANGED);
    }

    void DebugPanel::loadBreakpoints() {
        breakpoints = preferences.loadDebugBreakpoints(projectDirectory);
        rebuildBreakpoints();
        ctx().events.pushFrom(getNativeWindow().id, DEBUG_SOURCE_CHANGED);
    }

    void DebugPanel::rebuildBreakpoints() {
        breakpointList->removeAllItems();
        for (const auto &[file, lines] : breakpoints) {
            for (const auto line : lines) {
                const auto label = std::make_shared<Text>(std::format("{}:{}", file.string(), line));
                label->setUserData(DebugBreakpoint{file, line});
                breakpointList->addItem(label);
            }
        }
        if (breakpoints.empty()) {
            breakpointList->addItem(std::make_shared<Text>(_T("debug_no_breakpoints")));
        }
    }

}
