export module etabli.workbench.window;

import std;
import etabli.event_subscriptions;
import etabli.geometry_2d;
import etabli.native_window;
import etabli.ui.core;
import etabli.workbench.category_window;
import etabli.ui.desktop_icon;
import etabli.workbench.theme;
import etabli.workbench.tool_catalog;

export namespace etabli::workbench {
    class WorkbenchWindow {
    public:
        WorkbenchWindow(
            const NativeWindowConfiguration &configuration,
            const ToolCatalog &catalog,
            const theme::Theme &appearance);

        NativeWindow &getNativeWindow() { return window; }

    private:
        const ToolCatalog &catalog;
        const theme::Theme &appearance;
        NativeWindow window;
        std::shared_ptr<ui::Window> desktop;
        std::list<std::shared_ptr<CategoryWindow>> categories;
        std::map<std::string, Rect, std::less<>> savedRects;
        std::map<std::string, std::weak_ptr<ui::DesktopIcon>, std::less<>> categoryIcons;
        EventSubscriptions subscriptions;

        void openCategory(const std::string &id);
        void activateCategory(std::string_view id);
        void closeCategory(const std::string &id);
    };
}
