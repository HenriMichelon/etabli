module etabli.app.theme_settings_window;

import std;
import etabli.app.settings_window;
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
    ThemeSettingsWindow::ThemeSettingsWindow(
        Rect workspace,
        Rect rect,
        const theme::Theme &appearance)
        : SettingsWindow{
              _T("etabli_theme_settings"),
              workspace,
              rect,
              appearance.getLayout().categoryMinimumSize.height,
              appearance} {}

    void ThemeSettingsWindow::onAttach() {
        SettingsWindow::onAttach();
        auto &content = getContent();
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
        const auto status = content.create<ui::Text>(ui::Alignment::TOP, _T("etabli_theme_restart"));
        subscribe(ui::UIEvent::OnSelectItem, field->id, [themes = std::move(themes), status](const auto &event) {
            const auto index = static_cast<std::size_t>(event.payload.index);
            if (index < themes.size()) {
                const auto saved = theme::savePreferredTheme(themes[index].id);
                status->setText(_T(saved ? "etabli_theme_restart" : "etabli_theme_save_error"));
            }
        });
    }
}
