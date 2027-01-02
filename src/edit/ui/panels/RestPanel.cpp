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

module etabli.edit.ui.panel.rest;

import std;
import etabli.context;
import etabli.edit.events;
import etabli.edit.rest.client;
import etabli.edit.rest.history;
import etabli.edit.rest.request;
import etabli.edit.rest.sequence;
import etabli.edit.sources.lsp_types;
import etabli.edit.sources.source_editor_widget;
import etabli.syntax_http;
import etabli.edit.ui.theme;
import etabli.edit.ui.widgets;
import etabli.event_manager;
import etabli.json;
import etabli.locale;
import etabli.main_loop;
import etabli.native_window;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.drop_down_list;
import etabli.ui.event;
import etabli.ui.text_input_dialog;
import etabli.ui.tooltip;

namespace etabli::edit {
    namespace {
        std::string executionErrorPrefix() { return _T("rest_error") + ": "; }

        void showOutput(
            TextEditor &output,
            const std::string &text,
            HttpLogSyntax syntax = {}) {
            syntax.errorPrefix = executionErrorPrefix();
            output.setHighlighter(std::make_shared<HttpSyntaxHighlighter>(std::move(syntax)));
            output.setText(text);
        }

        std::string executionError(std::string_view message) { return executionErrorPrefix() + std::string{message}; }
    }

    RestPanel::RestPanel(
        const Theme &theme,
        ui::TooltipManager &tooltips,
        std::filesystem::path root)
        : theme{theme},
          tooltips{tooltips},
          root{std::move(root)} {}

    void RestPanel::onAttach() {
        const Widgets widgets{theme};
        const auto toolbar = widgets.addPanelToolbar(*this);
        cancel = widgets.addIconButton(*toolbar, "square.svg", ui::Alignment::LEFTCENTER);
        const auto toggle = widgets.addIconButton(*toolbar, "eye.svg", ui::Alignment::LEFTCENTER);
        const auto variables = widgets.addIconButton(*toolbar, "cog-pencil.svg", ui::Alignment::LEFTCENTER);
        tooltips.add(cancel, _T("rest_cancel"), false);
        tooltips.add(toggle, _T("rest_toggle_raw"), false);
        tooltips.add(variables, _T("rest_local_variables"), false);
        cancel->setEnabled(false);

        stepSelector = widgets.addToolbarSelector(*toolbar, ui::Alignment::LEFTCENTER);
        stepSelector->setPlaceHolder(_T("rest_responses"));
        historySelector = widgets.addToolbarSelector(*toolbar, ui::Alignment::LEFTCENTER);
        historySelector->setPlaceHolder(_T("rest_history"));

        output = create<TextEditor>(ui::Alignment::FILL, theme.GIT_MARKERS);
        output->setReadOnly(true);
        subscribe(ui::UIEvent::OnClick, cancel->id, [this](const auto &) { worker.request_stop(); });
        subscribe(ui::UIEvent::OnClick, toggle->id, [this](const auto &) {
            raw = !raw;
            showStep();
        });
        subscribe(ui::UIEvent::OnClick, variables->id, [this](const auto &) { editVariables(); });
        subscribe(ui::UIEvent::OnSelectItem, stepSelector->id, [this](const auto &event) {
            if (event.payload.index >= 0 && static_cast<std::size_t>(event.payload.index) < steps.size()) {
                selectedStep = static_cast<std::size_t>(event.payload.index);
                showStep();
            }
        });
        subscribe(ui::UIEvent::OnSelectItem, historySelector->id, [this](const auto &event) {
            const auto index = static_cast<std::size_t>(event.payload.index);
            if (index < history.size()) {
                const auto &entry = history[index];
                ctx().events.pushFrom(getNativeWindow().id, NAVIGATE_SOURCE, {entry.path, entry.line - 1, 0});
            }
            historySelector->select(ui::DropDownList::NO_ITEM);
        });
        subscribe(MainLoop::PROCESS, [this](const auto &) { poll(); });
        refreshHistory();
    }

    void RestPanel::onDetach() {
        worker.request_stop();
        if (worker.joinable()) {
            worker.join();
        }
        poll();
    }

    void RestPanel::run(const RestRunRequest &request) {
        if (pending.valid()) {
            return;
        }
        activeFile = request.path;
        steps.clear();
        stepSelector->removeAllItems();
        showOutput(*output, _T("rest_running"));
        cancel->setEnabled(true);

        std::packaged_task<HttpRunResult(std::stop_token)> task{
            [request, variables = localVariables, responses = cachedResponses[activeFile]](const auto stop) mutable {
                return runHttpSequence(request.text, request.line, variables, std::move(responses), stop);
            }};
        pending = task.get_future();
        worker = std::jthread{std::move(task)};
    }

    void RestPanel::poll() {
        if (!pending.valid() || pending.wait_for(std::chrono::seconds{0}) != std::future_status::ready) {
            return;
        }
        cancel->setEnabled(false);
        try {
            auto result = pending.get();
            if (result.steps.empty()) {
                showOutput(*output, executionError(result.error));
                return;
            }
            cachedResponses.insert_or_assign(activeFile, std::move(result.responses));
            steps = std::move(result.steps);
            std::vector<std::string> labels;
            std::vector<RestHistoryEntry> entries;
            const auto timestamp = std::format(
                "{:%F %T} UTC",
                std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now()));
            for (const auto &step : steps) {
                labels.push_back(
                    std::format(
                        "{} · {} · {}",
                        step.line,
                        step.method,
                        step.response.status > 0 ? std::to_string(step.response.status) : _T("rest_error")));
                if (step.sent) {
                    entries.push_back({activeFile, step.line, timestamp, step.method, step.url, step.response.status});
                }
            }
            selectedStep = steps.size() - 1;
            stepSelector->setItems(labels, labels.back());
            showStep();
            appendRestHistory(entries);
            refreshHistory();
        } catch (const std::exception &error) {
            showOutput(*output, executionError(error.what()) + "\n\n" + output->getText());
        }
    }

    void RestPanel::refreshHistory() {
        try {
            history = readRestHistory(root);
            std::ranges::reverse(history);
            std::vector<std::string> labels;
            for (const auto &entry : history) {
                labels.push_back(
                    std::format(
                        "{} · {} {} · {}",
                        entry.timestamp,
                        entry.method,
                        entry.url,
                        entry.status > 0 ? std::to_string(entry.status) : _T("rest_error")));
            }
            historySelector->setItems(labels);
        } catch (const std::exception &error) {
            showOutput(*output, executionError(error.what()));
        }
    }

    void RestPanel::showStep() {
        if (selectedStep >= steps.size()) {
            return;
        }
        const auto &step = steps[selectedStep];
        const auto &response = step.response;
        std::string text = std::format("{} {}\n", step.method, step.url);
        if (response.status > 0) {
            text += std::format("HTTP {} · {} ms\n", response.status, response.duration.count());
        }
        if (!response.error.empty()) {
            text += executionError(response.error) + "\n";
        }
        if (!response.headers.empty()) {
            text += "\n" + response.headers;
        }
        HttpLogSyntax syntax;
        if (!response.body.empty()) {
            text += "\n";
            syntax.firstBodyLine = std::ranges::count(text, '\n');
            const auto document = JsonDocument::tryParse(response.body);
            syntax.jsonBody = document.has_value();
            text += document && !raw ? document->dump() : response.body;
        }
        showOutput(*output, text, syntax);
    }

    void RestPanel::editVariables() {
        const auto dialog = std::make_shared<ui::TextInputDialog>(
            _T("rest_local_variables"),
            std::vector<std::string>{_T("rest_set_variable"), _T("dialog_cancel")},
            [panel = weak_from_this()](const std::string &text) -> std::string {
                const auto owner = std::static_pointer_cast<RestPanel>(panel.lock());
                const auto equals = text.find('=');
                const auto name = text.substr(0, equals);
                constexpr std::string_view characters{
                    "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-"};
                if (name.empty() || name.find_first_not_of(characters) != std::string::npos ||
                    equals == std::string::npos) {
                    return _T("rest_variable_format");
                }
                if (owner) {
                    owner->localVariables.insert_or_assign(name, text.substr(equals + 1));
                }
                return {};
            });
        dialog->add(*this);
        dialog->show();
    }
}
