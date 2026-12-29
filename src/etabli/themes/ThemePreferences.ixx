export module etabli.app.theme_preferences;

import std;
import etabli.ui.theme_document;

export namespace etabli::theme {
    std::vector<ui::ThemeInfo> availableThemes();
    std::string loadPreferredTheme();
    bool savePreferredTheme(const std::string &id);
}
