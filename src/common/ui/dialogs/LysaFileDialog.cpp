module;
#ifdef _WIN32
#include <windows.h>
#endif

module etabli.ui.lysa_file_dialog;

import etabli.event_manager;
import etabli.ui.alignment;
import etabli.ui.box;
import etabli.ui.check_box;
import etabli.ui.core;
import etabli.ui.dialog_box;
import etabli.ui.event;
import etabli.ui.text;

namespace etabli::ui {

    LysaFileDialog::LysaFileDialog(
        const OpenFileDialogOptions &options,
        const OpenFileDialog::SelectCallback &callback,
        const std::vector<OpenFileDialog::Filter> &filters,
        const std::string &defaultLocation,
        const std::string &title,
        const bool foldersOnly)
        : ModalDialog(
              title,
              {options.selectLabel,
               options.cancelLabel},
              360,
              440,
              options.resource),
          callback(callback ? callback : [](const std::string &) {}),
          filters(filters),
          directory(std::filesystem::u8path(defaultLocation)),
          foldersOnly(foldersOnly) {
        setCloseButtonVisible(true);
    }

    void LysaFileDialog::onShow() {
        if (tree) return;
        auto &dialog = getDialog();
        dialog.setDefaultButton(0);
        dialog.setCancelButton(1);
        auto &buttonBar = dialog.getButtonBar();
        const auto hiddenFiles = buttonBar.create<CheckBox>(Alignment::LEFTCENTER);
        hiddenFiles->setName("hidden_files");
        buttonBar.create<Text>(Alignment::LEFTCENTER, "Hidden files");
        subscribe(UIEvent::OnStateChange, hiddenFiles->id, [this, hiddenFiles](const auto &) {
            showHiddenFiles = hiddenFiles->getState() == CheckBox::CHECK;
            showDirectory(directory);
        });
        auto &content = dialog.getContent();
        location = content.create<TextEdit>(Alignment::TOP);
        location->setName("location");
        location->setSize(0.0f, 30.0f);
        tree = content.create<TreeView>(Alignment::FILL);
        tree->setName("entries");
        subscribe(UIEvent::OnSelectItem, dialog.id, [this](const EventMessage<UIEventItem> &event) {
            choose(event.payload.index);
        });
        subscribe(UIEvent::OnDoubleClickItem, tree->id, [this](const EventMessage<UIEventItem> &event) {
            if (!event.payload.item) return;
            const auto *entry = std::any_cast<Entry>(&event.payload.item->getUserData());
            if (!entry) return;
            if (entry->folder) showDirectory(entry->path);
            else if (!foldersOnly && tree->getSelectedItem() == event.payload.item) choose(0);
        });

        std::error_code error;
        std::filesystem::path initialFile;
        if (std::filesystem::is_regular_file(directory, error)) {
            initialFile = std::filesystem::canonical(directory, error);
            const auto parent = directory.parent_path();
            directory = parent;
        }
        if (!std::filesystem::is_directory(directory, error)) directory = std::filesystem::current_path(error);
        showDirectory(directory);
        if (!initialFile.empty()) {
            for (const auto &item : tree->getItems()) {
                const auto &entry = item->getUserData<Entry>();
                if (entry.path == initialFile) {
                    tree->select(item);
                    break;
                }
            }
        }
    }

    void LysaFileDialog::onDetach() {
        if (const auto reply = std::exchange(callback, {})) reply({});
    }

    bool LysaFileDialog::onKeyDown(const KeyCode key) {
        if ((key != KeyCode::enter && key != KeyCode::keypadEnter) || !location || getFocusedWidget() != location)
            return false;
        const auto path = std::filesystem::u8path(location->getText());
        if (!path.empty() && showDirectory(directory / path)) tree->setFocus();
        return true;
    }

    void LysaFileDialog::cancel() { finish({}); }

    bool LysaFileDialog::accepts(const std::filesystem::path &path) const {
        if (filters.empty()) return true;
        const auto extension = path.extension().string();
        for (const auto &filter : filters) {
            for (const auto part : filter.patterns | std::views::split(';')) {
                const std::string_view pattern(part.begin(), part.end());
                if (pattern == "*" ||
                    (extension.starts_with('.') && std::string_view(extension).substr(1) == pattern)) {
                    return true;
                }
            }
        }
        return false;
    }

    bool LysaFileDialog::isHidden(const std::filesystem::path &path) {
        if (path.filename().native().starts_with('.')) return true;
#ifdef _WIN32
        const auto attributes = GetFileAttributesW(path.c_str());
        return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_HIDDEN) != 0;
#else
        return false;
#endif
    }

    bool LysaFileDialog::showDirectory(const std::filesystem::path &path) {
        std::error_code error;
        const auto target = std::filesystem::canonical(path, error);
        if (error) return false;
        std::filesystem::directory_iterator entry(
            target,
            std::filesystem::directory_options::skip_permission_denied,
            error);
        if (error) return false;

        std::vector<Entry> updated;
        for (; entry != std::filesystem::directory_iterator{} && !error; entry.increment(error)) {
            if (!showHiddenFiles && isHidden(entry->path())) continue;
            std::error_code typeError;
            if (entry->is_directory(typeError)) {
                updated.push_back({entry->path(), true});
            } else if (!foldersOnly && entry->is_regular_file(typeError) && accepts(entry->path())) {
                updated.push_back({entry->path(), false});
            }
        }
        std::ranges::sort(updated, [](const Entry &a, const Entry &b) {
            if (a.folder != b.folder) return a.folder;
            return a.path.filename() < b.path.filename();
        });

        directory = target;
        const auto utf8 = directory.u8string();
        location->setText({utf8.begin(), utf8.end()});
        tree->removeAllItems();
        if (directory.has_parent_path() && directory.parent_path() != directory) {
            addEntry({directory.parent_path(), true}, "../");
        }
        for (const auto &item : updated) {
            auto label = item.path.filename().u8string();
            if (item.folder) label += u8"/";
            addEntry(item, {label.begin(), label.end()});
        }
        return true;
    }

    void LysaFileDialog::addEntry(
        const Entry &entry,
        const std::string &label) const {
        tree->addItem(std::make_shared<Text>(label))->setUserData(entry);
    }

    void LysaFileDialog::choose(const int button) {
        if (button == 1) {
            cancel();
            return;
        }
        const auto item = tree->getSelectedItem();
        const auto *selected = item ? std::any_cast<Entry>(&item->getUserData()) : nullptr;
        if (!foldersOnly && selected && selected->folder) {
            showDirectory(selected->path);
            return;
        }
        const auto path = selected ? selected->path : directory;
        std::error_code error;
        if (foldersOnly ? std::filesystem::is_directory(path, error) : std::filesystem::is_regular_file(path, error)) {
            const auto utf8 = path.u8string();
            finish({utf8.begin(), utf8.end()});
        }
    }

    void LysaFileDialog::finish(const std::string &path) {
        if (const auto reply = std::exchange(callback, {})) {
            hide();
            close();
            reply(path);
        }
    }
}
