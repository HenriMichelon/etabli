export module etabli.ui.dialog;

import std;
import etabli.native_window;
import etabli.ui.core;

export namespace etabli::ui {

    enum class OpenFileDialogMode { NATIVE, INTEGRATED };

    struct OpenFileDialogOptions {
        OpenFileDialogMode mode{OpenFileDialogMode::INTEGRATED};
        std::string selectLabel{"Select"};
        std::string cancelLabel{"Cancel"};
        std::string resource;
        std::string saveLabel{"Save"};
    };

    /**
     * %A modal asynchronous dialog opening a file or a directory.
     */
    class OpenFileDialog {
    public:
        /**
         * Callback called with the selected file or directory, or with an empty string if the
         * user cancelled the dialog or if the dialog can't be displayed.
         */
        using SelectCallback = std::function<void(const std::string &path)>;

        // Empty for the native backend
        using Cancel = std::function<void()>;

        /**
         * %A type of file displayed by the file dialogs.
         */
        struct Filter {
            //! Name displayed by the dialog
            std::string name;
            //! Extensions separated by a semicolon (eg "json;assets")
            std::string patterns;
        };

        static Cancel openFile(
            const Window &parent,
            const OpenFileDialogOptions &options,
            const SelectCallback &callback,
            const std::vector<Filter> &filters = {},
            const std::string &defaultLocation = "",
            const std::string &title = "");

        static Cancel openDirectory(
            const Window &parent,
            const OpenFileDialogOptions &options,
            const SelectCallback &callback,
            const std::string &defaultLocation = "",
            const std::string &title = "");

        static Cancel saveFile(
            const Window &parent,
            const OpenFileDialogOptions &options,
            const SelectCallback &callback,
            const std::string &defaultLocation = "",
            const std::string &suggestedName = "",
            const std::string &title = "");

        /**
         * Displays a dialog selecting an existing file.
         * @param parent Window the dialog is modal to.
         * @param callback Called with the selected file.
         * @param filters Types of file displayed by the dialog, all the files if empty.
         * @param defaultLocation Directory or file initially displayed.
         * @param title Dialog title or empty for the native default
         */
        static void openFile(
            const NativeWindow &parent,
            const SelectCallback &callback,
            const std::vector<Filter> &filters = {},
            const std::string &defaultLocation = "",
            const std::string &title = "");

        /**
         * Displays a dialog selecting an existing directory.
         * @param parent Window the dialog is modal to.
         * @param callback Called with the selected directory.
         * @param defaultLocation Directory initially displayed.
         * @param title Dialog title or empty for the native default.
         */
        static void openDirectory(
            const NativeWindow &parent,
            const SelectCallback &callback,
            const std::string &defaultLocation = "",
            const std::string &title = "");
    };

}
