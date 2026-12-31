module etabli.ui.dialog;

import std;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.ui.core;
import etabli.ui.file_chooser_dialog;

namespace etabli::ui {

    namespace {

        OpenFileDialog::Cancel showChooser(
            const Window &parent,
            const OpenFileDialogOptions &options,
            const OpenFileDialog::SelectCallback &callback,
            const std::vector<OpenFileDialog::Filter> &filters,
            const std::string &defaultLocation,
            const std::string &title,
            const FileChooserAction action,
            const std::string &suggestedName = "") {
            const auto dialog = std::make_shared<
                FileChooserDialog>(parent, options, callback, filters, defaultLocation, title, action, suggestedName);
            const auto canvasHeight = parent.getRenderer().getCanvasHeight();
            const auto width = std::min(
                VECTOR_2D_SCREEN_SIZE,
                canvasHeight < VECTOR_2D_SCREEN_SIZE ? dialog->getWidth() / parent.getAspectRatio()
                                                     : dialog->getWidth());
            const auto height = std::min(canvasHeight, dialog->getHeight());
            dialog->setRect({(VECTOR_2D_SCREEN_SIZE - width) / 2.0f, (canvasHeight - height) / 2.0f, width, height});
            dialog->add(parent);
            dialog->show();
            return [dialog = std::weak_ptr(dialog)] {
                if (const auto window = dialog.lock()) {
                    window->cancel();
                }
            };
        }

    }

    OpenFileDialog::Cancel OpenFileDialog::openFile(
        const Window &parent,
        const OpenFileDialogOptions &options,
        const SelectCallback &callback,
        const std::vector<Filter> &filters,
        const std::string &defaultLocation,
        const std::string &title) {
#ifdef _WIN32
        if (options.mode == OpenFileDialogMode::NATIVE) {
            openFile(parent.getNativeWindow(), callback, filters, defaultLocation, title);
            return {};
        }
#endif
        return showChooser(parent, options, callback, filters, defaultLocation, title, FileChooserAction::OPEN_FILE);
    }

    OpenFileDialog::Cancel OpenFileDialog::openDirectory(
        const Window &parent,
        const OpenFileDialogOptions &options,
        const SelectCallback &callback,
        const std::string &defaultLocation,
        const std::string &title) {
#ifdef _WIN32
        if (options.mode == OpenFileDialogMode::NATIVE) {
            openDirectory(parent.getNativeWindow(), callback, defaultLocation, title);
            return {};
        }
#endif
        return showChooser(parent, options, callback, {}, defaultLocation, title, FileChooserAction::OPEN_DIRECTORY);
    }

    OpenFileDialog::Cancel OpenFileDialog::saveFile(
        const Window &parent,
        const OpenFileDialogOptions &options,
        const SelectCallback &callback,
        const std::string &defaultLocation,
        const std::string &suggestedName,
        const std::string &title) {
        return showChooser(
            parent,
            options,
            callback,
            {},
            defaultLocation,
            title,
            FileChooserAction::SAVE_FILE,
            suggestedName);
    }
}
