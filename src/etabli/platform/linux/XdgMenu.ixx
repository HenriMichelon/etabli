export module etabli.app.xdg_menu;

import std;
import etabli.app.tool_catalog;

export namespace etabli {
    std::optional<std::vector<DesktopEntry>> loadXdgMenu();
}
