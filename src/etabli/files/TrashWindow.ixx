export module etabli.app.trash_window;

import std;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.app.workbench_window;
import etabli.geometry_2d;
import etabli.ui.text;

export namespace etabli {
    class TrashWindow final : public WorkbenchWindow {
    public:
        TrashWindow(
            Rect workspace,
            Rect initialRect,
            const theme::Theme &appearance,
            const WindowStateStore &windowStates,
            const std::optional<WindowState> &saved);

        void onAttach() override;
        void onDetach() override;
        void refresh();
        WindowState getState() const;
        void saveState() const;

    private:
        const WindowStateStore &windowStates;
        std::shared_ptr<ui::Text> status;
        std::vector<std::string> entries;

        void showEntries();
        void toggleView() override;
        void onZoomChanged() override;
        void onHiddenFilesChanged() override;
    };
}
