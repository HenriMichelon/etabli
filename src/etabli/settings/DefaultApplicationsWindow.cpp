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

module etabli.app.default_applications_window;

import std;
import etabli.app.applications.events;
import etabli.app.file_operations;
import etabli.app.preferences;
import etabli.app.settings_window;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.drop_down_list;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.panel;
import etabli.ui.scroll_bar;
import etabli.ui.tab_container;
import etabli.ui.table;
import etabli.ui.text;
import etabli.ui.text_edit;
import etabli.ui.value_select;
import etabli.window_event;

namespace etabli {
    const WindowStateKey DefaultApplicationsWindow::STATE_KEY{"default_applications", ""};

    DefaultApplicationsWindow::DefaultApplicationsWindow(
        Rect workspace,
        const theme::Theme &appearance,
        std::optional<WindowState> state)
        : SettingsWindow{
              _T("etabli_default_applications"),
              workspace,
              state ? state->rect : appearance.getDefaultApplicationInitialRect(),
              appearance.getDefaultApplicationMinimumSize().height,
              appearance},
          restoredState{std::move(state)} {}

    void DefaultApplicationsWindow::onAttach() {
        SettingsWindow::onAttach();
        overrides = EtabliPreferences{}.getDefaultApplications();
        tabs = getForm().create<ui::TabContainer>(ui::Alignment::FILL);
        auto internet = tabs->createTab<ui::Panel>(_T("etabli_default_applications_internet"));
        addRole(*internet, WEB_APPLICATION, "etabli_default_applications_web", "etabli_default_applications_web_hint");
        addRole(
            *internet,
            MAIL_APPLICATION,
            "etabli_default_applications_mail",
            "etabli_default_applications_mail_hint");
        auto utilities = tabs->createTab<ui::Panel>(_T("etabli_default_applications_utilities"));
        addRole(
            *utilities,
            DIRECTORY_APPLICATION,
            "etabli_default_applications_files",
            "etabli_default_applications_files_hint");
        addRole(
            *utilities,
            TERMINAL_APPLICATION,
            "etabli_default_applications_terminal",
            "etabli_default_applications_terminal_hint");
        auto other = tabs->createTab<ui::Panel>(_T("etabli_default_applications_other"));
        createAssociations(*other);
        const auto updateScrollBar = [this] {
            const auto &scroll = getScrollBar();
            const auto showingAssociations = tabs->getSelected() == tabs->getCount() - 1;
            if (scroll) {
                scroll->setVisible(showingAssociations);
            }
            if (showingAssociations && restoredState) {
                refreshAssociations();
                if (scroll) {
                    scroll->setValue(restoredState->scrollPosition);
                }
                restoredState.reset();
            }
        };
        if (restoredState) {
            tabs->select(std::clamp(restoredState->sortColumn, 0, tabs->getCount() - 1));
        }
        subscribe(ui::UIEvent::OnSelectItem, tabs->id, [updateScrollBar](const auto &) { updateScrollBar(); });
        updateScrollBar();
    }

    bool DefaultApplicationsWindow::onKeyDown(KeyCode key) {
        if (key == KeyCode::escape) {
            requestClose();
            return true;
        }
        if ((key == KeyCode::enter || key == KeyCode::keypadEnter) && table && getFocusedWidget() == table) {
            const auto row = static_cast<std::size_t>(table->getSelectedRow());
            if (row < filteredTypes.size()) {
                selectAssociation(filteredTypes[row]);
                association->setFocus();
                association->open();
                return true;
            }
        }
        return SettingsWindow::onKeyDown(key);
    }

    WindowState DefaultApplicationsWindow::getState() const {
        return {
            .rect = getRect(),
            .selection = filter ? filter->getText() + "\n" + selectedType : std::string{},
            .scrollPosition = restoredState    ? restoredState->scrollPosition
                              : getScrollBar() ? getScrollBar()->getValue()
                                               : 0.0f,
            .sortColumn = tabs ? tabs->getSelected() : 0};
    }

    void DefaultApplicationsWindow::addRole(
        ui::Panel &panel,
        const std::string &type,
        const char *label,
        const char *description) {
        panel.create<ui::Text>(ui::Alignment::TOP, _T(label));
        panel.create<ui::Text>(ui::Alignment::TOP, _T(description));
        auto control = panel.create<ui::DropDownList>(
            std::format("height={}", appearance.getSettingsFieldHeight()),
            ui::Alignment::TOP);
        auto choices = installedFileApplications(type);
        std::ranges::stable_sort(choices, {}, &InstalledFileApplication::label);
        updateChoices(*control, type, choices);
        subscribe(
            ui::UIEvent::OnSelectItem,
            control->id,
            [this, control, type, choices = std::move(choices)](const auto &event) {
                saveChoice(type, choices, event.payload.index);
                updateChoices(*control, type, choices);
            });
    }

    void DefaultApplicationsWindow::createAssociations(ui::Panel &panel) {
        types = registeredFileTypes();
        std::erase_if(types, [](const auto &type) {
            return type == DIRECTORY_APPLICATION || type.starts_with("x-scheme-handler/");
        });
        const auto row = panel.create<ui::Panel>(
            std::format("height={}", appearance.getSettingsFieldHeight()),
            ui::Alignment::TOP);
        row->create<ui::Text>(ui::Alignment::LEFTCENTER, _T("etabli_default_applications_filter"));
        filter = row->create<ui::TextEdit>(ui::Alignment::FILL);
        if (restoredState) {
            const auto separator = restoredState->selection.find('\n');
            filter->setText(restoredState->selection.substr(0, separator));
            if (separator != std::string::npos) {
                selectedType = restoredState->selection.substr(separator + 1);
            }
        }
        const auto footer = panel.create<ui::Panel>(
            std::format("height={}", appearance.getSettingsFieldHeight()),
            ui::Alignment::BOTTOM);
        count = footer->create<ui::Text>(ui::Alignment::RIGHTCENTER);
        association = footer->create<ui::DropDownList>(ui::Alignment::FILL);
        association->setPlaceHolder(_T("etabli_default_applications_choose_type"));

        table = panel.create<ui::Table>(
            ui::Alignment::FILL,
            appearance.getDirectorySelectionResource(),
            getScrollBar());
        const auto widths = appearance.getDefaultApplicationsColumnWidths();
        table->addColumn(_T("etabli_default_applications_type"), widths[0], false, false);
        table->addColumn(_T("etabli_default_applications_status"), widths[1], false, false);
        table->addColumn(_T("etabli_default_applications_application"), widths[2], false, false);
        table->setColumnFitOrder({2, 0, 1});
        subscribe(ui::UIEvent::OnTextChange, filter->id, [this](const auto &) { refreshAssociations(); });
        subscribe(ui::UIEvent::OnClickItem, table->id, [this](const auto &event) {
            const auto index = static_cast<std::size_t>(event.payload.index);
            if (index < filteredTypes.size()) {
                selectAssociation(filteredTypes[index]);
            }
        });
        subscribe(ui::UIEvent::OnSelectItem, association->id, [this](const auto &event) {
            if (!selectedType.empty()) {
                saveChoice(selectedType, associationChoices, event.payload.index);
                refreshAssociations();
            }
        });
        refreshAssociations();
    }

    void DefaultApplicationsWindow::refreshAssociations() {
        auto query = filter->getText();
        std::ranges::transform(query, query.begin(), [](unsigned char ch) {
            return ch >= 'A' && ch <= 'Z' ? static_cast<char>(ch - 'A' + 'a') : static_cast<char>(ch);
        });
        filteredTypes.clear();
        std::ranges::copy_if(types, std::back_inserter(filteredTypes), [&query](const auto &type) {
            return type.contains(query);
        });
        const auto selected = std::ranges::find(filteredTypes, selectedType);
        const auto index = selected == filteredTypes.end() ? ui::Table::NO_ROW
                                                           : static_cast<int>(selected - filteredTypes.begin());
        table->setRowModel(
            static_cast<int>(filteredTypes.size()),
            [this](int row, int column) {
                const auto &type = filteredTypes[row];
                if (column == 0) {
                    return std::make_shared<ui::Text>(type);
                }
                if (column == 1) {
                    return std::make_shared<ui::Text>(
                        _T(overrides.contains(type) ? "etabli_default_applications_custom"
                                                    : "etabli_default_applications_system"));
                }
                return std::make_shared<ui::Text>(applicationLabel(type));
            },
            index);
        const auto size = filteredTypes.size();
        count->setText(std::vformat(_T("etabli_default_applications_count"), std::make_format_args(size)));
        const auto type = index == ui::Table::NO_ROW ? std::string{} : *selected;
        selectAssociation(type);
    }

    void DefaultApplicationsWindow::selectAssociation(const std::string &type) {
        if (type.empty()) {
            selectedType.clear();
            associationChoices.clear();
            association->removeAllItems();
            association->setEnabled(false);
            return;
        }
        selectedType = type;
        associationChoices = installedFileApplications(type);
        std::ranges::stable_sort(associationChoices, {}, &InstalledFileApplication::label);
        updateChoices(*association, type, associationChoices);
        association->setEnabled(true);
    }

    void DefaultApplicationsWindow::updateChoices(
        ui::DropDownList &control,
        const std::string &type,
        const std::vector<InstalledFileApplication> &choices) {
        auto label = type == DIRECTORY_APPLICATION ? std::string{"Établi"} : systemLabel(type);
        if (type != DIRECTORY_APPLICATION) {
            const auto system = _T("etabli_default_applications_system");
            label = label.empty() ? system : std::format("{} ({})", system, label);
        }
        std::vector<std::string> labels{label};
        auto selected = label;
        const auto preferred = overrides.find(type);
        for (const auto &choice : choices) {
            auto display = choice.label;
            if (std::ranges::count(choices, display, &InstalledFileApplication::label) > 1 || display == label) {
                display = std::format("{} ({})", display, choice.id);
            }
            if (preferred != overrides.end() && choice.id == preferred->second) {
                selected = display;
            }
            labels.push_back(std::move(display));
        }
        control.setItems(labels, selected);
    }

    void DefaultApplicationsWindow::saveChoice(
        const std::string &type,
        const std::vector<InstalledFileApplication> &choices,
        int index) {
        if (index < 0 || static_cast<std::size_t>(index) > choices.size()) {
            return;
        }
        const auto id = index == 0 ? std::string{} : choices[index - 1].id;
        try {
            EtabliPreferences{}.setDefaultApplication(type, id);
            if (id.empty()) {
                overrides.erase(type);
            } else {
                overrides[type] = id;
            }
        } catch (const std::exception &error) {
            ctx().events.push(TOOL_LAUNCH_FAILED, {_T("etabli_default_applications"), error.what()});
        }
    }

    std::string DefaultApplicationsWindow::systemLabel(const std::string &type) {
        const auto cached = systemLabels.find(type);
        if (cached != systemLabels.end()) {
            return cached->second;
        }
        return systemLabels.emplace(type, systemFileApplication(type)).first->second;
    }

    std::string DefaultApplicationsWindow::applicationLabel(const std::string &type) {
        if (const auto preferred = overrides.find(type); preferred != overrides.end()) {
            const auto choices = installedFileApplications(type);
            const auto chosen = std::ranges::find(choices, preferred->second, &InstalledFileApplication::id);
            if (chosen != choices.end()) {
                return chosen->label;
            }
        }
        return systemLabel(type);
    }
}
