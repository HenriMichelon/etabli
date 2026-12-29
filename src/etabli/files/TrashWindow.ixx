export module etabli.app.trash_window;

import std;
import etabli.app.file_operations;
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
        static constexpr int DELETION_DATE_COLUMN{1};

        const WindowStateStore &windowStates;
        std::shared_ptr<ui::Text> status;
        std::vector<TrashEntry> trashEntries;
        std::vector<TrashEntry> entries;
        int sortColumn{};
        bool sortDescending{};

        std::set<std::string> selectedIds() const;
        void sortEntries();
        void showEntries(const std::set<std::string> &selected);
        void showMenu(
            float x,
            float y);
        void confirmDeletion(const std::vector<TrashEntry> &selection);
        void applyAction(
            const std::vector<TrashEntry> &selection,
            TrashAction action);
        void toggleView() override;
        void onZoomChanged() override;
        void onHiddenFilesChanged() override;

        void onNameFilterChanged() override;
    };
}
