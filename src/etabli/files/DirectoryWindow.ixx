export module etabli.app.directory_window;

import std;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.directory_watcher;
import etabli.event_subscriptions;
import etabli.geometry_2d;
import etabli.ui.floating_window;
import etabli.ui.text;
import etabli.ui.text_edit;
import etabli.types;
import etabli.ui.core;
import etabli.ui.button;
import etabli.ui.icon_grid;
import etabli.ui.ruler_popup;
import etabli.ui.icon_svg;
import etabli.ui.table;
import etabli.window_event;

export namespace etabli {
    struct FileClipboard {
        std::filesystem::path source;
        bool move{};
    };

    struct DirectoryEntry {
        std::filesystem::path path;
        bool folder{};
        std::optional<std::uintmax_t> size;
        std::optional<std::filesystem::file_time_type> modified;
    };

    class DirectoryWindow final : public ui::FloatingWindow {
    public:
        DirectoryWindow(
            std::string title,
            std::vector<std::filesystem::path> roots,
            Rect workspace,
            Rect initialRect,
            const theme::Theme &appearance,
            FileClipboard &clipboard,
            const WindowStateStore &windowStates,
            WindowStateKey locationKey,
            std::optional<std::filesystem::path> initialDirectory,
            std::optional<WindowState> initialState);

        void saveState();
        std::optional<std::filesystem::path> getCurrentDirectory() const;
        float getZoom() const { return zoom; }
        bool isListView() const { return view == View::LIST; }

        void onAttach() override;
        void onDetach() override;
        bool onKeyDown(KeyCode key) override;
        bool onShortcutKey(const Key &key) override;

    private:
        enum class View { LIST, ICONS };
        enum class Sort { NAME, TYPE, SIZE, DATE };
        enum class Action { OPEN, NEW_FOLDER, RENAME, COPY, CUT, PASTE, TRASH };

        const theme::Theme &appearance;
        FileClipboard &clipboard;
        const WindowStateStore &windowStates;
        WindowStateKey locationKey;
        std::optional<std::filesystem::path> initialDirectory;
        std::optional<WindowState> initialState;
        std::vector<std::filesystem::path> roots;
        std::vector<std::filesystem::path> history;
        std::size_t historyIndex{};
        Rect lastSavedWindowRect;
        std::optional<WindowState> savedState;
        Sort sort{Sort::NAME};
        bool descending{};
        View view{View::ICONS};
        std::unique_ptr<DirectoryWatcher> watcher;
        EventSubscriptions subscriptions;
        std::shared_ptr<ui::TextEdit> location;
        std::shared_ptr<ui::TextEdit> nameInput;
        std::shared_ptr<ui::Text> status;
        std::shared_ptr<ui::Table> table;
        std::shared_ptr<ui::IconGrid> iconGrid;
        std::shared_ptr<ui::Button> viewButton;
        std::shared_ptr<ui::Button> zoomButton;
        std::weak_ptr<ui::RulerPopup> zoomPopup;
        float zoom{1.0f};
        std::shared_ptr<ui::IconSVG> viewGlyph;
        std::vector<DirectoryEntry> entries;
        std::optional<std::filesystem::path> renameSource;

        WindowStateKey currentStateKey() const;
        void showCurrentLocation();
        void setView(View newView);
        void navigate(const std::filesystem::path &path);
        void stepHistory(int direction);
        void activate(const std::filesystem::path &path);
        void refresh();
        void presentEntries(const std::filesystem::path &selected);
        void showEntries(const std::filesystem::path &selected);
        void clearView();
        void toggleView();
        void applyZoom();
        void toggleZoomPopup();
        void closeZoomPopup();
        ui::Widget &activeView() const;
        void watchDirectory();
        void showStatus(const std::string &message);
        std::shared_ptr<ui::Widget> createCell(
            int32 row,
            int32 column) const;
        void runAction(Action action);
        void startNameInput(std::optional<std::filesystem::path> source);
        void submitName();
        void showMenu(
            float x,
            float y);
        std::filesystem::path selectedPath() const;
        bool isVolumeList() const;
    };
}
