export module etabli.app.desktop_settings_home_window;

import etabli.app.theme;
import etabli.app.workbench_window;
import etabli.geometry_2d;
import etabli.types;
import etabli.window_event;

export namespace etabli {
    class DesktopSettingsHomeWindow : public WorkbenchWindow {
    public:
        DesktopSettingsHomeWindow(
            Rect workspace,
            Rect rect,
            bool listView,
            float zoom,
            bool showHiddenFiles,
            const theme::Theme &appearance);

        void onAttach() override;
        bool shouldFocusFirstWidgetOnRestore() const override { return false; }

    private:
        bool onShortcutKey(const Key &key) override;
        void toggleView() override;
        void onZoomChanged() override;
        void showEntry(int32 selection);

        void onNameFilterChanged() override;
    };
}
