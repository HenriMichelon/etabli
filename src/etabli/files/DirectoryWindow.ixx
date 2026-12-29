export module etabli.app.directory_window;

import std;
import etabli.app.theme;
import etabli.directory_watcher;
import etabli.event_subscriptions;
import etabli.geometry_2d;
import etabli.ui.floating_window;
import etabli.ui.text;
import etabli.ui.text_edit;
import etabli.ui.tree_view;
import etabli.window_event;

export namespace etabli {
    struct FileClipboard {
        std::filesystem::path source;
        bool move{};
    };

    class DirectoryWindow final : public ui::FloatingWindow {
    public:
        DirectoryWindow(
            std::string title,
            std::vector<std::filesystem::path> roots,
            Rect workspace,
            Rect initialRect,
            const theme::Theme &appearance,
            FileClipboard &clipboard);

        void onAttach() override;
        void onDetach() override;
        bool onKeyDown(KeyCode key) override;
        bool onShortcutKey(const Key &key) override;

    private:
        enum class Sort { NAME, TYPE, SIZE, DATE };
        enum class Action { OPEN, NEW_FOLDER, RENAME, COPY, CUT, PASTE, TRASH, NAME, TYPE, SIZE, DATE };

        const theme::Theme &appearance;
        FileClipboard &clipboard;
        std::vector<std::filesystem::path> roots;
        std::vector<std::filesystem::path> history;
        std::size_t historyIndex{};
        Sort sort{Sort::NAME};
        bool descending{};
        std::unique_ptr<DirectoryWatcher> watcher;
        EventSubscriptions subscriptions;
        std::shared_ptr<ui::TextEdit> location;
        std::shared_ptr<ui::TextEdit> nameInput;
        std::shared_ptr<ui::Text> status;
        std::shared_ptr<ui::TreeView> tree;
        std::optional<std::filesystem::path> renameSource;

        void navigate(const std::filesystem::path &path);
        void stepHistory(int direction);
        void activate(const std::filesystem::path &path);
        void refresh();
        void watchDirectory();
        void changeSort(Sort order);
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
