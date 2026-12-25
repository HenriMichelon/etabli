module etabli.ui.dialog;

import etabli.ui.core;
import etabli.ui.lysa_file_dialog;

namespace etabli::ui {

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
        const auto dialog = std::make_shared<LysaFileDialog>(options, callback, filters, defaultLocation, title, false);
        dialog->add(parent);
        dialog->show();
        return [dialog = std::weak_ptr(dialog)] {
            if (const auto window = dialog.lock()) window->cancel();
        };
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
        const auto dialog = std::make_shared<LysaFileDialog>(
            options,
            callback,
            std::vector<Filter>{},
            defaultLocation,
            title,
            true);
        dialog->add(parent);
        dialog->show();
        return [dialog = std::weak_ptr(dialog)] {
            if (const auto window = dialog.lock()) window->cancel();
        };
    }
}
