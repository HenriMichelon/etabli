module etabli.edit.golang_project;

import std;
import etabli.context;
import etabli.edit.context;
import etabli.edit.events;
import etabli.edit.projects.golang.actions;
import etabli.edit.projects.golang.helper;
import etabli.edit.projects.golang.output_panel;
import etabli.edit.projects.golang.toolbar;
import etabli.edit.ui.panel.bottom;
import etabli.edit.ui.theme;
import etabli.event_manager;
import etabli.event_subscriptions;
import etabli.locale;
import etabli.log;
import etabli.process_runner;
import etabli.resources.unique;
import etabli.ui.core;

namespace etabli::edit {
    GoProject::GoProject(std::filesystem::path directory)
        : directory{std::move(directory)},
          go{this->directory} {}

    void GoProject::attachBottomTabs(
        BottomPanel &panel,
        Context &context,
        const Theme &theme,
        const std::string &label) {
        bottomPanel = &panel;
        output = std::make_shared<GoOutputPanel>(theme, context.tooltipManager);
        outputLabel = _T("tab_go_output") + " — " + label;

        subscriptions.subscribe(GO_REQUEST_STATE, eventTarget.id, [this](const auto &) {
            commands = go.detectCommands();
            publishState();
        });
        subscriptions.subscribe(GO_RUN, eventTarget.id, [this](const auto &event) { run(event.payload); });
        subscriptions.subscribe(GO_STOP, eventTarget.id, [this](const auto &event) { stop(event.payload); });
        subscriptions.subscribe(GO_OUTPUT_LINE, eventTarget.id, [this](const auto &event) {
            output->append(event.payload.name, event.payload.message);
        });
        subscriptions.subscribe(GO_COMMAND_EXIT, eventTarget.id, [this](const auto &event) {
            const auto &[name, code] = event.payload;
            executions.erase(name);
            const auto level = code == 0 ? LogLevel::INFO : LogLevel::WARNING;
            output->append(name, {level, std::vformat(_T("go_command_exit"), std::make_format_args(code))});
            publishState();
        });
    }

    void GoProject::setProjectActive(bool selected) {
        if (active == selected) {
            return;
        }
        active = selected;
        if (active) {
            bottomPanel->addProjectTab(output, "golang.svg", outputLabel);
            bottomPanel->selectProjectTab(output);
        } else {
            bottomPanel->removeProjectTab(output);
        }
    }

    std::shared_ptr<ui::Widget> GoProject::createToolbar(
        Context &context,
        const Theme &theme) const {
        return std::make_shared<GoToolBar>(context, theme, eventTarget.id);
    }

    void GoProject::publishState() const {
        std::vector<GoCommandState> state;
        for (const auto &name : commands) {
            const auto execution = executions.find(name);
            state.push_back(
                {name, execution != executions.end(), execution != executions.end() && execution->second.stopping});
        }
        for (const auto &[name, execution] : executions) {
            if (!std::ranges::binary_search(commands, name)) {
                state.push_back({name, true, execution.stopping});
            }
        }
        ctx().events.push(GO_STATE_CHANGED, std::move(state), eventTarget.id);
    }

    void GoProject::run(const std::string &name) {
        if (!active || executions.contains(name) || !std::ranges::binary_search(commands, name)) {
            return;
        }
        bottomPanel->showProjectTab(output);
        output->showCommand(name);
        try {
            auto process = go.run(
                name,
                [id = eventTarget.id, name](ProcessStreamType stream, const std::string &line) {
                    const auto level = stream == ProcessStreamType::STDERR ? LogLevel::WARNING : LogLevel::INFO;
                    ctx().events.push(GO_OUTPUT_LINE, {name, {level, line, line}}, id);
                },
                [id = eventTarget.id, name](int code) { ctx().events.push(GO_COMMAND_EXIT, {name, code}, id); });
            executions.emplace(name, GoExecution{std::move(process)});
        } catch (const std::exception &error) {
            output->append(name, {LogLevel::ERROR, error.what()});
        }
        publishState();
    }

    void GoProject::stop(const std::string &name) {
        if (const auto execution = executions.find(name);
            active && execution != executions.end() && !execution->second.stopping) {
            execution->second.stopping = true;
            execution->second.process->terminate();
            publishState();
        }
    }
}
