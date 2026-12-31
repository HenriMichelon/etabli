export module etabli.ui.file_chooser_dialog;

import std;
import etabli.window_event;
import etabli.ui.core;
import etabli.ui.dialog;
import etabli.ui.modal_dialog;
import etabli.ui.text_edit;
import etabli.ui.tree_view;

namespace etabli::ui {
    export enum class FileChooserAction { OPEN_FILE, OPEN_DIRECTORY, SAVE_FILE };

    struct FileChooserEntry {
        std::filesystem::path path;
        bool folder;
    };

    export class FileChooserDialog : public ModalDialog {
    public:
        FileChooserDialog(
            const Window &parent,
            const OpenFileDialogOptions &options,
            const OpenFileDialog::SelectCallback &callback,
            const std::vector<OpenFileDialog::Filter> &filters,
            const std::string &defaultLocation,
            const std::string &title,
            FileChooserAction action,
            const std::string &suggestedName = "");

        void setMultipleSelection(const std::function<void(const std::vector<std::string> &)> &callback);

        void setFileFilter(const std::function<bool(const std::filesystem::path &)> &filter);

        void onShow() override;

        void onDetach() override;

        bool onKeyDown(KeyCode key) override;

        void cancel();

    private:
        static constexpr float DEFAULT_WIDTH{360.0f};
        static constexpr float DEFAULT_HEIGHT{440.0f};

        OpenFileDialog::SelectCallback callback;
        std::vector<OpenFileDialog::Filter> filters;
        std::function<void(const std::vector<std::string> &)> multipleCallback;
        std::function<bool(const std::filesystem::path &)> fileFilter;
        std::filesystem::path directory;
        FileChooserAction action;
        std::string suggestedName;
        std::string cancelLabel;
        bool showHiddenFiles{false};
        std::shared_ptr<TextEdit> location;
        std::shared_ptr<TextEdit> filename;
        std::shared_ptr<TreeView> tree;

        bool accepts(const std::filesystem::path &path) const;

        static bool isHidden(const std::filesystem::path &path);

        bool showDirectory(const std::filesystem::path &path);

        void addEntry(
            const FileChooserEntry &entry,
            const std::string &label) const;

        void choose(int button);

        void chooseSavePath();

        void finishMultiple();

        void finish(const std::string &path);
    };
}
