export module etabli.app.file_chooser_portal;

import std;
import etabli.app.theme;
import etabli.native_window;
import etabli.ui.core;

export namespace etabli {

    class FileChooserPortal {
    public:
        FileChooserPortal(
            const NativeWindowConfiguration &configuration,
            const theme::Theme &appearance,
            const ui::Window &desktop);
        ~FileChooserPortal();

        void process();
        void appendWindows(std::vector<NativeWindow *> &windows);

    private:
        struct Impl;
        std::unique_ptr<Impl> impl;
    };

}
