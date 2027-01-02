export module etabli.app.theme_preferences;

import std;
import etabli.app.theme;
import etabli.ui.theme_document;
import etabli.ui.icon_theme;

export namespace etabli::theme {
    std::vector<ui::ThemeInfo> availableThemes();
    std::string loadPreferredTheme();
    bool savePreferredTheme(const std::string &id);
    std::vector<ui::IconThemeInfo> availableIconThemes(std::string_view themeId);
    Theme loadPreferredAppearance();
    bool savePreferredIconTheme(const std::string &id);
    bool savePreferredCursorTheme(const std::string &id);
}
