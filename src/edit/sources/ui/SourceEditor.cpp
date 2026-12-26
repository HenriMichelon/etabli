module etabli.edit.sources.source_editor;

import etabli.context;
import etabli.edit.events;
import etabli.locale;
import etabli.log;
import etabli.ui.alignment;
import etabli.ui.event;
import etabli.window_event;

namespace etabli::edit {
    namespace {
        constexpr std::string_view UTF8_BOM{"\xef\xbb\xbf"};

        std::string readSource(const std::filesystem::path &path) {
            if (!std::filesystem::is_regular_file(path)) {
                throw std::runtime_error{_T("git_open_failed")};
            }
            std::ifstream input{path, std::ios::binary};
            if (!input) {
                throw std::runtime_error{_T("git_open_failed")};
            }
            std::string text{std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
            if (input.bad() || text.contains('\0')) {
                throw std::runtime_error{_T("git_open_failed")};
            }
            return text;
        }
    }

    SourceEditor::SourceEditor(const std::filesystem::path &path,
                               ui::TooltipManager &tooltips)
        : Widget{WIDGET},
          path{path},
          tooltips{tooltips},
          editor{std::make_shared<TextEditor>()},
          onDisk{readSource(path)} {
        const auto filename = path.filename().u8string();
        editor->setFileName({filename.begin(), filename.end()});
        editor->setText(onDisk.starts_with(UTF8_BOM) ? onDisk.substr(UTF8_BOM.size()) : onDisk);
        savedLines = editor->getLines();
    }

    void SourceEditor::onAttach() {
        setPadding(0.0f);
        skipInvisibleChildren(true);
        searchBar = create<SearchBar>(ui::Alignment::TOP, *editor, tooltips);
        add(editor, ui::Alignment::FILL);
        subscribe(ui::UIEvent::OnKeyDown, editor->id, [this](const auto &event) {
            if (event.payload.key == KeyCode::escape && searchBar->isVisible()) {
                searchBar->handleKey(event.payload.key);
            }
        });
    }

    void SourceEditor::onDetach() { searchBar.reset(); }

    void SourceEditor::find(const bool replace) {
        if (searchBar) {
            searchBar->open(replace);
        }
    }

    void SourceEditor::documentChanged() {
        editor->setModified(editor->getLines() != savedLines);
        if (searchBar) {
            searchBar->documentChanged();
        }
    }

    void SourceEditor::removeTooltips() { searchBar->removeTooltips(); }

    std::string SourceEditor::diskText(const std::string &text) const {
        std::string result;
        if (onDisk.starts_with(UTF8_BOM)) {
            result += UTF8_BOM;
        }
        const auto newline = onDisk.find('\n');
        if (newline != std::string::npos && newline > 0 && onDisk[newline - 1] == '\r') {
            for (const auto character : text) {
                if (character == '\n') {
                    result += '\r';
                }
                result += character;
            }
        } else {
            result += text;
        }
        return result;
    }

    void SourceEditor::writeFile(const std::string &text) {
        if (std::filesystem::canonical(path) != path || readSource(path) != onDisk) {
            throw std::runtime_error{_T("source_error_changed")};
        }
        const auto directory = path.parent_path() / std::format(".edit-save-{}", std::random_device{}());
        if (!std::filesystem::create_directory(directory)) {
            throw std::runtime_error{_T("source_error_write")};
        }
        const auto temporary = directory / path.filename();
        const auto cleanup = [&] {
            std::error_code error;
            std::filesystem::remove(temporary, error);
            std::filesystem::remove(directory, error);
        };
        try {
            std::ofstream output{temporary, std::ios::binary};
            output << text;
            output.close();
            if (!output) {
                throw std::runtime_error{_T("source_error_write")};
            }
            std::filesystem::permissions(temporary, std::filesystem::status(path).permissions());
            if (std::filesystem::canonical(path) != path || readSource(path) != onDisk) {
                throw std::runtime_error{_T("source_error_changed")};
            }
            std::filesystem::rename(temporary, path);
        } catch (...) {
            cleanup();
            throw;
        }
        cleanup();
    }

    bool SourceEditor::save() {
        if (!editor->isModified()) {
            return true;
        }
        try {
            auto lines = editor->getLines();
            auto bytes = diskText(editor->getText());
            if (bytes != onDisk) {
                writeFile(bytes);
            }
            onDisk = std::move(bytes);
            savedLines = std::move(lines);
            editor->setModified(false);
            const auto &name = editor->getFileName();
            ctx().events.push(LOG_MESSAGE,
                              {LogLevel::INFO, std::vformat(_T("source_saved"), std::make_format_args(name))});
            return true;
        } catch (const std::exception &error) {
            const auto &name = editor->getFileName();
            const auto reason = std::string_view{error.what()};
            ctx().events.push(
                LOG_MESSAGE,
                {LogLevel::ERROR, std::vformat(_T("source_error_save"), std::make_format_args(name, reason))});
            return false;
        }
    }
}
