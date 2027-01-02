export module etabli.app.desktop_settings_home_window;

import std;
import etabli.app.desktop_shortcut;
import etabli.app.events;
import etabli.app.theme;
import etabli.app.workbench_window;
import etabli.event_manager;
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
            bool displaySettingsAvailable,
            const theme::Theme &appearance,
            bool managedIdleAvailable = false);

        void onAttach() override;
        bool shouldFocusFirstWidgetOnRestore() const override { return false; }

    protected:
        DesktopSettingsHomeWindow(
            Rect workspace,
            Rect rect,
            bool listView,
            float zoom,
            bool showHiddenFiles,
            const theme::Theme &appearance);

    private:
        struct Entry {
            std::string label;
            const char *icon;
            std::string_view shortcutId;
            const Event<SettingsWindowSource> *open;
        };

        std::vector<Entry> entries;
        bool displaySettingsAvailable;
        bool managedIdleAvailable;
        bool hardware{};

        DesktopSettingsHomeWindow(
            Rect workspace,
            Rect rect,
            bool listView,
            float zoom,
            bool showHiddenFiles,
            bool displaySettingsAvailable,
            const theme::Theme &appearance,
            bool managedIdleAvailable,
            bool hardware);

        std::optional<DesktopShortcut> getDesktopShortcut(int32 row) const override;
        bool onShortcutKey(const Key &key) override;
        void toggleView() override;
        void onZoomChanged() override;
        void showEntries(int32 selection);
        void openEntry(int32 index) const;

        void onNameFilterChanged() override;
    };
}
