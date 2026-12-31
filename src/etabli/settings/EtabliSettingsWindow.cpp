module etabli.app.etabli_settings_window;

import std;
import etabli.app.events;
import etabli.language_preferences;
import etabli.context;
import etabli.event_manager;
import etabli.app.settings_window;
import etabli.ui.form_window;
import etabli.app.theme;
import etabli.app.theme_preferences;
import etabli.geometry_2d;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.drop_down_list;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.ui.theme_document;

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
        const auto preferred = theme::loadPreferredTheme();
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
        const auto status = content.create<ui::Text>(ui::Alignment::TOP);
        subscribe(THEME_CHANGE_FAILED, [field, status, selectedLabel](const auto &) {
            field->setItems(field->getItems(), selectedLabel);
            status->setText(_T("etabli_theme_change_error"));
        });
        subscribe(ui::UIEvent::OnSelectItem, field->id, [themes = std::move(themes), status](const auto &event) {
            const auto index = static_cast<std::size_t>(event.payload.index);
            if (index < themes.size()) {
                status->setText("");
                ctx().events.push(REQUEST_THEME_CHANGE, themes[index].id);
            }
        });
    }
}
