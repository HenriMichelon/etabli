export module etabli.app.settings_home_window;

import std;
import etabli.app.desktop_shortcut;
import etabli.app.theme;
import etabli.app.workbench_window;
import etabli.geometry_2d;
import etabli.types;
import etabli.window_event;

export namespace etabli {
    class SettingsHomeWindow : public WorkbenchWindow {
    public:
        SettingsHomeWindow(
            Rect workspace,
            Rect rect,
            bool listView,
            float zoom,
            bool showHiddenFiles,
            const theme::Theme &appearance,
            bool hardwareAvailable);
        void onAttach() override;
        bool shouldFocusFirstWidgetOnRestore() const override { return false; }

    private:
        std::vector<int32> visibleEntries;
        bool hardwareAvailable;

        std::optional<DesktopShortcut> getDesktopShortcut(int32 row) const override;
        std::array<
            DesktopShortcut,
            5>
        getShortcuts() const;
        bool onShortcutKey(const Key &key) override;
        void toggleView() override;
        void onZoomChanged() override;
        void showEntries(int32 selection);

        void onNameFilterChanged() override;
    };
}
