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

module etabli.app.etabli_settings_window;

import std;
import etabli.resources.cursor_images;
import etabli.app.events;
import etabli.app.preferences;
import etabli.language_preferences;
import etabli.context;
import etabli.event_manager;
import etabli.app.settings_window;
import etabli.ui.form_window;
import etabli.app.theme;
import etabli.app.theme_preferences;
import etabli.geometry_2d;
import etabli.locale;
import etabli.ui.confirm_dialog;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.check_box;
import etabli.ui.check_widget;
import etabli.ui.drop_down_list;
import etabli.ui.dialog_box;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.modal_dialog;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.ui.theme_document;
import etabli.ui.icon_theme;

namespace etabli {
    EtabliSettingsWindow::EtabliSettingsWindow(
        Rect workspace,
        Rect rect,
        const theme::Theme &appearance)
        : SettingsWindow{
              _T("etabli_application_settings"),
              workspace,
              rect,
              appearance.getLayout().categoryMinimumSize.height,
              appearance} {}

    void EtabliSettingsWindow::onAttach() {
        SettingsWindow::onAttach();
        auto &content = getForm();
        content.create<ui::Text>(ui::Alignment::TOP, _T("etabli_language_settings"));
        const std::array<std::string, 3> languages{"auto", "en", "fr"};
        const auto language = loadPreferredLanguage();
        const auto languageIndex = static_cast<int>(std::ranges::find(languages, language) - languages.begin());
        const auto languageField = content.create<ui::DropDownList>(
            std::format("height={}", appearance.getSettingsFieldHeight()),
            ui::Alignment::TOP,
            std::vector<std::string>{_T("etabli_language_auto"), "English", "Français"},
            languageIndex);
        const auto languageLabel = languageField->getSelectedItem();
        subscribe(LANGUAGE_CHANGE_FAILED, [languageField, languageLabel](const auto &) {
            languageField->setItems(languageField->getItems(), languageLabel);
        });
        subscribe(ui::UIEvent::OnSelectItem, languageField->id, [languages, language](const auto &event) {
            const auto index = static_cast<std::size_t>(event.payload.index);
            if (index < languages.size() && languages[index] != language) {
                ctx().events.push(REQUEST_LANGUAGE_CHANGE, languages[index]);
            }
        });

        content.create<ui::Text>(ui::Alignment::TOP, _T("etabli_theme_settings"));
        auto themes = theme::availableThemes();
        const auto &preferred = appearance.getId();
        const auto selected = std::ranges::find(themes, preferred, &ui::ThemeInfo::id);
        std::vector<std::string> names;
        names.reserve(themes.size());
        for (const auto &theme : themes) {
            names.push_back(theme.name);
        }
        const auto field = content.create<ui::DropDownList>(
            std::format("height={}", appearance.getSettingsFieldHeight()),
            ui::Alignment::TOP,
            std::move(names),
            selected == themes.end() ? ui::DropDownList::NO_ITEM : static_cast<int>(selected - themes.begin()));
        const auto selectedLabel = field->getSelectedItem();
        subscribe(THEME_CHANGE_FAILED, [this, field, selectedLabel](const auto &) {
            field->setItems(field->getItems(), selectedLabel);
            ctx().events.push(
                SHOW_ERROR_DIALOG,
                {_T("etabli_theme_settings"), _T("etabli_theme_change_error"), weak_from_this()});
        });
        subscribe(ui::UIEvent::OnSelectItem, field->id, [themes = std::move(themes)](const auto &event) {
            const auto index = static_cast<std::size_t>(event.payload.index);
            if (index < themes.size()) {
                ctx().events.push(REQUEST_THEME_CHANGE, themes[index].id);
            }
        });

        const auto addThemeOverride = [this, &content](
                                          const std::string &title,
                                          const std::string &error,
                                          const std::string &preferredId,
                                          std::vector<std::string> ids,
                                          std::vector<std::string> names,
                                          const Event<std::string> &request,
                                          const Event<> &failed) {
            content.create<ui::Text>(ui::Alignment::TOP, title);
            ids.emplace(ids.begin());
            names.insert(names.begin(), _T("etabli_theme_automatic"));
            const auto selected = std::ranges::find(ids, preferredId);
            const auto field = content.create<ui::DropDownList>(
                std::format("height={}", appearance.getSettingsFieldHeight()),
                ui::Alignment::TOP,
                std::move(names),
                selected == ids.end() ? 0 : static_cast<int>(selected - ids.begin()));
            const auto label = field->getSelectedItem();
            subscribe(failed, [this, field, label, title, error](const auto &) {
                field->setItems(field->getItems(), label);
                ctx().events.push(SHOW_ERROR_DIALOG, {title, error, weak_from_this()});
            });
            subscribe(
                ui::UIEvent::OnSelectItem,
                field->id,
                [&request, preferredId, ids = std::move(ids)](const auto &event) {
                    const auto index = static_cast<std::size_t>(event.payload.index);
                    if (index < ids.size() && ids[index] != preferredId) {
                        ctx().events.push(request, ids[index]);
                    }
                });
        };

        std::vector<std::string> iconThemeIds;
        std::vector<std::string> iconThemeNames;
        for (auto &iconTheme : theme::availableIconThemes(appearance.getId())) {
            iconThemeIds.push_back(std::move(iconTheme.id));
            iconThemeNames.push_back(std::move(iconTheme.name));
        }
        addThemeOverride(
            _T("etabli_icon_theme_settings"),
            _T("etabli_icon_theme_change_error"),
            appearance.getIconThemeId(),
            std::move(iconThemeIds),
            std::move(iconThemeNames),
            REQUEST_ICON_THEME_CHANGE,
            ICON_THEME_CHANGE_FAILED);

        const auto cursorThemes = getAvailableCursorSets();
        addThemeOverride(
            _T("etabli_cursor_theme_settings"),
            _T("etabli_cursor_theme_change_error"),
            appearance.getCursorThemeId(),
            cursorThemes,
            cursorThemes,
            REQUEST_CURSOR_THEME_CHANGE,
            CURSOR_THEME_CHANGE_FAILED);

        const auto clickRow = createFormRow(appearance.getSettingsFieldHeight());
        const auto doubleClick = clickRow->create<ui::CheckBox>(ui::Alignment::LEFTCENTER);
        doubleClick->setState(
            EtabliPreferences{}.getOpenOnDoubleClick() ? ui::CheckWidget::CHECK : ui::CheckWidget::UNCHECK);
        clickRow->create<ui::Text>(ui::Alignment::LEFTCENTER, _T("etabli_open_on_double_click"));
        subscribe(ui::UIEvent::OnStateChange, doubleClick->id, [this, doubleClick](const auto &) {
            const auto enabled = doubleClick->getState() == ui::CheckWidget::CHECK;
            try {
                EtabliPreferences{}.setOpenOnDoubleClick(enabled);
                ctx().events.push(OPEN_ON_DOUBLE_CLICK_CHANGED, enabled);
            } catch (const std::exception &error) {
                doubleClick->setState(enabled ? ui::CheckWidget::UNCHECK : ui::CheckWidget::CHECK);
                ctx().events.push(
                    SHOW_ERROR_DIALOG,
                    {_T("etabli_open_on_double_click"), error.what(), weak_from_this()});
            }
        });

        const auto clear = content.create<ui::Button>(
            std::format("height={}", appearance.getSettingsFieldHeight()),
            ui::Alignment::TOP);
        clear->create<ui::Text>(ui::Alignment::CENTER, _T("etabli_clear_window_states"));
        subscribe(ui::UIEvent::OnClick, clear->id, [this](const auto &) {
            const auto dialog = std::make_shared<ui::ConfirmDialog>(
                _T("etabli_clear_window_states"),
                _T("etabli_clear_window_states_confirmation"),
                std::vector<std::string>{_T("etabli_clear_window_states_confirm")});
            dialog->setOnClose([source = id, weak = std::weak_ptr{dialog}](auto button) {
                if (const auto confirmation = weak.lock()) {
                    confirmation->close();
                }
                if (button == ui::ConfirmDialog::BUTTON_CONFIRM) {
                    ctx().events.push(OnClearWindowStates, source);
                }
            });
            dialog->setCloseButtonVisible(true);
            dialog->add(*this);
            dialog->getDialog().setCancelButton(ui::DialogBox::NO_BUTTON);
            dialog->getDialog().setDefaultButton(ui::DialogBox::NO_BUTTON);
            dialog->show();
        });
    }
}
