module;
#ifdef _WIN32
#include <windows.h>
#endif

module etabli.ui.file_chooser_dialog;

import std;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.resources.font;
import etabli.types;
import etabli.window_event;
import etabli.ui.alignment;
import etabli.ui.box;
import etabli.ui.check_box;
import etabli.ui.core;
import etabli.ui.confirm_dialog;
import etabli.ui.dialog;
import etabli.ui.dialog_box;
import etabli.ui.event;
import etabli.ui.selection;
import etabli.ui.text;
import etabli.ui.text_edit;
import etabli.ui.text_input_dialog;
import etabli.ui.tree_view;

namespace etabli::ui {

    namespace {

        float layoutSize(
            const Window &parent,
            const std::string &name,
            const float fallback) {
            const auto value = parent.getStyle().getOption(name);
            float size{};
            const auto result = std::from_chars(value.data(), value.data() + value.size(), size);
            if (result.ec == std::errc{} && result.ptr == value.data() + value.size() && std::isfinite(size) &&
                size > 0.0f) {
                return size;
            }
            return fallback;
        }

        void sizeField(TextEdit &field) {
            float width, height;
            field.getFont()->getSize("X", field.getFontScale(), width, height);
            field.setSize(0.0f, height + 2.0f * TextInputDialog::DEFAULT_EDIT_PADDING);
        }

    }

    FileChooserDialog::FileChooserDialog(
        const Window &parent,
        const OpenFileDialogOptions &options,
        const OpenFileDialog::SelectCallback &callback,
        const std::vector<OpenFileDialog::Filter> &filters,
        const std::string &defaultLocation,
        const std::string &title,
        const FileChooserAction action,
        const std::string &suggestedName)
        : ModalDialog(
              title,
              {action == FileChooserAction::SAVE_FILE ? options.saveLabel : options.selectLabel,
               options.cancelLabel},
              layoutSize(
                  parent,
                  "file_chooser_width",
                  DEFAULT_WIDTH),
              layoutSize(
                  parent,
                  "file_chooser_height",
                  DEFAULT_HEIGHT),
              options.resource),
          callback(callback ? callback : [](const std::string &) {}),
          filters(filters),
          directory(std::filesystem::u8path(defaultLocation)),
          action(action),
          suggestedName(suggestedName),
          cancelLabel(options.cancelLabel) {
        setCloseButtonVisible(true);
    }

    void FileChooserDialog::setMultipleSelection(
        const std::function<void(const std::vector<std::string> &)> &callback) {
        multipleCallback = callback;
    }

    void FileChooserDialog::setFileFilter(const std::function<bool(const std::filesystem::path &)> &filter) {
        fileFilter = filter;
    }

    void FileChooserDialog::onShow() {
        if (tree) {
            return;
        }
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
        sizeField(*location);
        if (action == FileChooserAction::SAVE_FILE) {
            filename = content.create<TextEdit>(Alignment::BOTTOM, suggestedName);
            filename->setName("filename");
            sizeField(*filename);
            filename->setFocus();
        }
        tree = content.create<TreeView>(Alignment::FILL);
        tree->setName("entries");
        if (multipleCallback) {
            tree->setSelectionMode(SelectionMode::MULTI);
        }
        subscribe(UIEvent::OnSelectItem, dialog.id, [this](const EventMessage<UIEventItem> &event) {
            choose(event.payload.index);
        });
        subscribe(UIEvent::OnDoubleClickItem, tree->id, [this](const EventMessage<UIEventItem> &event) {
            if (!event.payload.item) {
                return;
            }
            const auto *entry = std::any_cast<FileChooserEntry>(&event.payload.item->getUserData());
            if (!entry) {
                return;
            }
            if (entry->folder) {
                showDirectory(entry->path);
            } else if (action == FileChooserAction::OPEN_FILE && tree->getSelectedItem() == event.payload.item) {
                choose(0);
            }
        });
        subscribe(UIEvent::OnSelectItem, tree->id, [this](const EventMessage<UIEventItem> &event) {
            if (filename && event.payload.item) {
                const auto &entry = event.payload.item->getUserData<FileChooserEntry>();
                if (!entry.folder) {
                    const auto name = entry.path.filename().u8string();
                    filename->setText({name.begin(), name.end()});
                }
            }
        });

        std::error_code error;
        std::filesystem::path initialFile;
        if (std::filesystem::is_regular_file(directory, error)) {
            initialFile = std::filesystem::canonical(directory, error);
            const auto parent = directory.parent_path();
            directory = parent;
        }
        if (!std::filesystem::is_directory(directory, error)) {
            directory = std::filesystem::current_path(error);
        }
        showDirectory(directory);
        if (!initialFile.empty()) {
            for (const auto &item : tree->getItems()) {
                const auto &entry = item->getUserData<FileChooserEntry>();
                if (entry.path == initialFile) {
                    tree->select(item);
                    break;
                }
            }
        }
    }

    void FileChooserDialog::onDetach() {
        if (const auto reply = std::exchange(multipleCallback, {})) {
            reply({});
        }
        if (const auto reply = std::exchange(callback, {})) {
            reply({});
        }
    }

    bool FileChooserDialog::onKeyDown(const KeyCode key) {
        if ((key != KeyCode::enter && key != KeyCode::keypadEnter) || !location || getFocusedWidget() != location) {
            return false;
        }
        const auto path = std::filesystem::u8path(location->getText());
        if (!path.empty() && showDirectory(directory / path)) {
            tree->setFocus();
        }
        return true;
    }

    void FileChooserDialog::cancel() { finish({}); }

    bool FileChooserDialog::accepts(const std::filesystem::path &path) const {
        if (fileFilter && !fileFilter(path)) {
            return false;
        }
        if (filters.empty()) {
            return true;
        }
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

    bool FileChooserDialog::isHidden(const std::filesystem::path &path) {
        if (path.filename().u8string().starts_with(u8'.')) {
            return true;
        }
#ifdef _WIN32
        const auto attributes = GetFileAttributesW(path.c_str());
        return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_HIDDEN) != 0;
#else
        return false;
#endif
    }

    bool FileChooserDialog::showDirectory(const std::filesystem::path &path) {
        std::error_code error;
        const auto target = std::filesystem::canonical(path, error);
        if (error) {
            return false;
        }
        std::filesystem::directory_iterator entry(
            target,
            std::filesystem::directory_options::skip_permission_denied,
            error);
        if (error) {
            return false;
        }

        std::vector<FileChooserEntry> updated;
        for (; entry != std::filesystem::directory_iterator{} && !error; entry.increment(error)) {
            if (!showHiddenFiles && isHidden(entry->path())) {
                continue;
            }
            std::error_code typeError;
            if (entry->is_directory(typeError)) {
                updated.push_back({entry->path(), true});
            } else if (
                action != FileChooserAction::OPEN_DIRECTORY && entry->is_regular_file(typeError) &&
                accepts(entry->path())) {
                updated.push_back({entry->path(), false});
            }
        }
        std::ranges::sort(updated, [](const FileChooserEntry &a, const FileChooserEntry &b) {
            if (a.folder != b.folder) {
                return a.folder;
            }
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
            if (item.folder) {
                label += u8"/";
            }
            addEntry(item, {label.begin(), label.end()});
        }
        return true;
    }

    void FileChooserDialog::addEntry(
        const FileChooserEntry &entry,
        const std::string &label) const {
        tree->addItem(std::make_shared<Text>(label))->setUserData(entry);
    }

    void FileChooserDialog::choose(const int button) {
        if (button == 1) {
            cancel();
            return;
        }
        if (action == FileChooserAction::SAVE_FILE) {
            chooseSavePath();
            return;
        }
        const auto item = tree->getSelectedItem();
        const auto *selected = item ? std::any_cast<FileChooserEntry>(&item->getUserData()) : nullptr;
        if (action != FileChooserAction::OPEN_DIRECTORY && selected && selected->folder) {
            showDirectory(selected->path);
            return;
        }
        if (multipleCallback && selected) {
            finishMultiple();
            return;
        }
        const auto path = selected ? selected->path : directory;
        std::error_code error;
        if (action == FileChooserAction::OPEN_DIRECTORY ? std::filesystem::is_directory(path, error)
                                                        : std::filesystem::is_regular_file(path, error)) {
            const auto utf8 = path.u8string();
            finish({utf8.begin(), utf8.end()});
        }
    }

    void FileChooserDialog::chooseSavePath() {
        const auto name = std::filesystem::u8path(filename->getText());
        if (name.empty() || name.has_root_path() || name.has_parent_path() || name == "." || name == "..") {
            filename->setFocus();
            return;
        }

        std::error_code error;
        if (!std::filesystem::is_directory(directory, error)) {
            return;
        }
        const auto target = directory / name;
        const auto status = std::filesystem::symlink_status(target, error);
        if (status.type() != std::filesystem::file_type::not_found &&
            (error || !std::filesystem::is_regular_file(target, error))) {
            return;
        }

        const auto utf8 = target.u8string();
        const std::string path{utf8.begin(), utf8.end()};
        if (!std::filesystem::exists(status)) {
            finish(path);
            return;
        }

        const auto confirmation = std::make_shared<ConfirmDialog>(
            "Replace file",
            "A file with this name already exists. Replace it?",
            std::vector<std::string>{"Replace", cancelLabel});
        confirmation->setOnClose(
            [chooser = weak_from_this(), dialog = std::weak_ptr{confirmation}, path](const int32 button) {
                if (const auto window = dialog.lock()) {
                    window->close();
                }
                if (const auto owner = chooser.lock(); owner && button == ConfirmDialog::BUTTON_CONFIRM) {
                    static_cast<FileChooserDialog &>(*owner).finish(path);
                }
            });
        const auto &bounds = getRect();
        confirmation->setPos(
            bounds.x + (bounds.width - confirmation->getWidth()) / 2.0f,
            bounds.y + (bounds.height - confirmation->getHeight()) / 2.0f);
        confirmation->add(static_cast<const Window &>(*this));
        confirmation->getDialog().setDefaultButton(1);
        confirmation->show();
    }

    void FileChooserDialog::finishMultiple() {
        std::vector<std::string> paths;
        for (const auto &item : tree->getSelectedItems()) {
            const auto &entry = item->getUserData<FileChooserEntry>();
            std::error_code error;
            if (action == FileChooserAction::OPEN_DIRECTORY ? std::filesystem::is_directory(entry.path, error)
                                                            : std::filesystem::is_regular_file(entry.path, error)) {
                const auto utf8 = entry.path.u8string();
                paths.emplace_back(utf8.begin(), utf8.end());
            }
        }
        if (!paths.empty()) {
            const auto reply = std::exchange(multipleCallback, {});
            callback = {};
            hide();
            close();
            reply(paths);
        }
    }

    void FileChooserDialog::finish(const std::string &path) {
        if (const auto reply = std::exchange(multipleCallback, {})) {
            callback = {};
            hide();
            close();
            reply(path.empty() ? std::vector<std::string>{} : std::vector<std::string>{path});
        }
        if (const auto reply = std::exchange(callback, {})) {
            hide();
            close();
            reply(path);
        }
    }
}
