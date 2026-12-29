export module etabli.app.applications.xdg_menu;

import std;
import etabli.app.applications.tool_catalog;

export namespace etabli {
    std::optional<std::vector<DesktopEntry>> loadXdgMenu();
}
