export module etabli.ui.lysa_file_dialog;

import std;
import etabli.window_event;
import etabli.ui.dialog;
import etabli.ui.modal_dialog;
import etabli.ui.text_edit;
import etabli.ui.tree_view;

namespace etabli::ui {
    export class LysaFileDialog : public ModalDialog {
    public:
        LysaFileDialog(
            const OpenFileDialogOptions &options,
            const OpenFileDialog::SelectCallback &callback,
            const std::vector<OpenFileDialog::Filter> &filters,
            const std::string &defaultLocation,
            const std::string &title,
            bool foldersOnly);

        void onShow() override;

        void onDetach() override;

        bool onKeyDown(KeyCode key) override;

        void cancel();

    private:
        struct Entry {
            std::filesystem::path path;
            bool folder;
        };

        OpenFileDialog::SelectCallback callback;
        std::vector<OpenFileDialog::Filter> filters;
        std::filesystem::path directory;
        bool foldersOnly;
        bool showHiddenFiles{false};
        std::shared_ptr<TextEdit> location;
        std::shared_ptr<TreeView> tree;

        bool accepts(const std::filesystem::path &path) const;

        static bool isHidden(const std::filesystem::path &path);

        bool showDirectory(const std::filesystem::path &path);

        void addEntry(
            const Entry &entry,
            const std::string &label) const;

        void choose(int button);

        void finish(const std::string &path);
    };
}
