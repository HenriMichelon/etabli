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

export module etabli.edit.sources.debug_panel;

import std;
import etabli.edit.project_preferences;
import etabli.edit.sources.debug_actions;
import etabli.edit.sources.debug_session;
import etabli.edit.ui.panel.terminal;
import etabli.edit.ui.theme;
import etabli.timer;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.drop_down_list;
import etabli.ui.list_box;
import etabli.ui.text;
import etabli.ui.tooltip;
import etabli.ui.tree_view;

export namespace etabli::edit {

    class DebugPanel : public ui::Widget {
    public:
        DebugPanel(
            const Theme &theme,
            ui::TooltipManager &tooltips,
            const std::filesystem::path &projectDirectory,
            ProjectPreferences &preferences,
            std::function<void()> startSelectedTarget);

        void setProjectActive(bool active);
        void onAttach() override;
        void start(
            const std::filesystem::path &directory,
            const std::function<std::unique_ptr<DebugSession>()> &createSession);
        void onDetach() override;

    private:
        enum class Action { START, RESUME, PAUSE, STOP, STEP_INTO, STEP_OVER, STEP_OUT };

        using Variables = std::vector<DebugSession::Variable>;
        using VariableRow = std::shared_ptr<ui::TreeView::Item>;

        struct VariablePage {
            std::shared_ptr<const Variables> values;
            std::size_t first;
            std::size_t end;
        };

        struct VariableExpansion {
            std::string key;
        };

        static constexpr std::size_t VARIABLE_PAGE_SIZE{64};

        const Theme &theme;
        ui::TooltipManager &tooltips;
        const std::filesystem::path projectDirectory;
        ProjectPreferences &preferences;
        std::function<void()> startSelectedTarget;
        std::unique_ptr<DebugSession> session;
        std::shared_ptr<Timer> timer;
        DebugSession::State state{DebugSession::State::TERMINATED};
        ProjectBreakpoints breakpoints;
        std::filesystem::path directory;
        std::optional<DebugBreakpoint> executionLocation;
        std::shared_ptr<ui::Text> outputLine;
        std::vector<DebugSession::Thread> threads;
        std::vector<DebugSession::Frame> frames;
        std::shared_ptr<ui::Text> stateLabel;
        std::array<std::shared_ptr<ui::Button>, 7> controls;
        std::shared_ptr<ui::DropDownList> threadList;
        std::shared_ptr<ui::ListBox> stackList;
        std::shared_ptr<ui::TreeView> variableTree;
        std::shared_ptr<const Variables> variables;
        std::size_t variablesRevision{0};
        bool variablesDirty{true};
        std::shared_ptr<ui::ListBox> breakpointList;
        std::shared_ptr<ui::ListBox> outputList;
        std::shared_ptr<TerminalPanel> terminal;
        bool outputLineComplete{true};
        bool breakpointKeyPressed{};
        bool projectActive{};

        std::shared_ptr<ui::Button> addButton(
            ui::Widget &parent,
            const char *icon,
            const char *label,
            std::function<void()> callback);
        void runAction(Action action);
        void reset();
        void poll();
        void setState(DebugSession::State next);
        void setExecutionLocation(
            const std::filesystem::path &file,
            std::size_t line);
        void openSource(
            const std::filesystem::path &file,
            std::size_t line) const;
        void setThreads(const std::vector<DebugSession::Thread> &value);
        void setFrames(const std::vector<DebugSession::Frame> &value);
        void setVariables(const Variables &value);
        void rebuildVariables();
        void addVariablePage(
            const VariablePage &page,
            const VariableRow &parent);
        void addVariable(
            const std::shared_ptr<const Variables> &values,
            const DebugSession::Variable &variable,
            const VariableRow &parent);
        void expandVariable(const VariableRow &row);
        void requestVariableExpansion(
            const VariableRow &row,
            const std::string &key);
        void copyFrames() const;
        void copyVariables() const;
        static void appendVariable(
            std::string &text,
            const ui::TreeView::Item &row,
            std::size_t depth);
        static void appendVariable(
            std::string &text,
            const DebugSession::Variable &variable,
            std::size_t depth);
        void toggleBreakpointAtCaret() const;
        void setBreakpoint(
            const DebugBreakpoint &location,
            bool enabled);
        void clearBreakpoints();
        void loadBreakpoints();
        void rebuildBreakpoints();
    };
}
