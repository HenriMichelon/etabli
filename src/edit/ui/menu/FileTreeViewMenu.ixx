export module etabli.edit.ui.menu.file_tree_view;

import std;
import etabli.types;
import etabli.ui.popup;

export namespace etabli::edit {
    class FileTreeViewMenu : public ui::Popup {
    public:
        FileTreeViewMenu(
            float x,
            float y,
            unique_id windowId,
            std::filesystem::path path,
            std::filesystem::path directory,
            std::vector<std::filesystem::path> selection,
            bool isFile,
            std::function<void()> closeMenu);

        void eventAttach() override;

    private:
        unique_id windowId;
        std::filesystem::path path;
        std::filesystem::path directory;
        std::vector<std::filesystem::path> selection;
        bool isFile;
        std::function<void()> closeMenu;
    };
}
