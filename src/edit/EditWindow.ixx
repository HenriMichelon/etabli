export module etabli.edit.window;

import std;
import etabli.edit.context;
import etabli.edit.main_tool_bar;
import etabli.edit.preferences;
import etabli.edit.status_bar;
import etabli.edit.ui.panel.filesystems;
import etabli.edit.ui.theme;
import etabli.geometry_2d;
import etabli.locale;
import etabli.native_window;
import etabli.renderers.vector_2d;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.dialog_box;
import etabli.ui.event;
import etabli.ui.modal_dialog;
import etabli.ui.text;
import etabli.ui.tree_view;
import etabli.ui.dialog;

export namespace etabli::edit {
    class EditWindow {
    public:
        EditWindow(
            const NativeWindowConfiguration &configuration,
            std::function<void()> requestQuit)
            : theme{Theme::load()},
              window{configuration},
              context{
                  window,
                  std::move(requestQuit)},
              statusBar{
                  window,
                  theme},
              sidebar{window.createUiWindow(
                  Rect{
                      0.0f,
                      30.0f,
                      360.0f,
                      VECTOR_2D_SCREEN_SIZE - 68.0f})},
              mainToolBar{
                  context,
                  theme,
                  [this] { selectProject(); }} {
            std::error_code error;
            const auto lastProject = preferences.getLastProject();
            if (std::filesystem::is_directory(lastProject, error)) {
                showProject(lastProject);
            } else {
                showProject(std::filesystem::current_path(error));
                selectProject();
            }
        }

        NativeWindow &getNativeWindow() { return window; }

    private:
        Theme theme;
        NativeWindow window;
        Context context;
        StatusBar statusBar;
        Preferences preferences;
        std::shared_ptr<ui::Window> sidebar;
        std::filesystem::path projectDirectory;
        MainToolBar mainToolBar;

        void showProject(const std::filesystem::path &directory) {
            sidebar->setWidget(
                std::make_shared<FileSystemsPanel>(
                    theme,
                    context.tooltipManager,
                    directory,
                    [this](const std::filesystem::path &file, std::size_t line) { openSource(file, line); }));
            sidebar->show();
            projectDirectory = directory;
        }

        void openSource(
            const std::filesystem::path &file,
            const std::size_t line) {
            const auto filename = file.filename().u8string();
            const auto dialog = std::make_shared<ui::ModalDialog>(
                std::string{filename.begin(), filename.end()},
                std::vector<std::string>{_T("git_close")},
                800.0f,
                600.0f);
            dialog->add(*sidebar);
            auto &box = dialog->getDialog();
            box.setCancelButton(0);
            const auto tree = box.getContent().create<ui::TreeView>(ui::Alignment::FILL);
            std::shared_ptr<ui::TreeView::Item> target;
            tree->updateItems([&] {
                auto source = std::ifstream{file};
                if (!source) {
                    tree->addItem(std::make_shared<ui::Text>(_T("git_open_failed")));
                    return;
                }
                std::size_t number = 0;
                for (std::string text; std::getline(source, text);) {
                    ++number;
                    const auto item = tree->addItem(std::make_shared<ui::Text>(std::format("{:>5}  {}", number, text)));
                    if (number <= line) {
                        target = item;
                    }
                }
            });
            dialog->subscribe(ui::UIEvent::OnSelectItem, box.id, [weak = std::weak_ptr{dialog}](const auto &) {
                if (const auto current = weak.lock()) {
                    current->close();
                }
            });
            dialog->show();
            if (target) {
                tree->select(target, true, false);
                tree->scrollToItem(target);
            }
        }

        void selectProject() {
            const auto location = projectDirectory.u8string();
            ui::OpenFileDialog::openDirectory(
                *sidebar,
                {},
                [this](const std::string &path) {
                    if (path.empty()) {
                        return;
                    }
                    std::error_code error;
                    const auto directory = std::filesystem::absolute(
                        std::filesystem::path{std::u8string{path.begin(), path.end()}},
                        error);
                    if (!error && std::filesystem::is_directory(directory, error)) {
                        showProject(directory);
                        preferences.setLastProject(directory);
                    }
                },
                {location.begin(), location.end()},
                _T("open_project"));
        }
    };
}
