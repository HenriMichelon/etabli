export module etabli.edit.window;

import std;
import etabli.context;
import etabli.edit.events;
import etabli.edit.sources.source_editor_widget;
import etabli.edit.context;
import etabli.edit.main_tool_bar;
import etabli.edit.preferences;
import etabli.edit.status_bar;
import etabli.edit.ui.panel.bottom;
import etabli.edit.ui.panel.docked;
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
              sidebar{std::make_shared<DockedPanel>(
                  Rect{
                      0.0f,
                      DOCK_BOTTOM,
                      DEFAULT_SIDEBAR_WIDTH,
                      DOCK_TOP - DOCK_BOTTOM},
                  theme,
                  _T("files_tab"),
                  ui::Window::RESIZEABLE_RIGHT)},
              bottomPanel{std::make_shared<BottomPanel>(
                  Rect{
                      DEFAULT_SIDEBAR_WIDTH,
                      DOCK_BOTTOM,
                      VECTOR_2D_SCREEN_SIZE - DEFAULT_SIDEBAR_WIDTH,
                      DEFAULT_BOTTOM_HEIGHT},
                  theme,
                  context.tooltipManager)},
              mainToolBar{
                  context,
                  theme,
                  [this] { selectProject(); }} {
            sidebar->setMinimumSize(160.0f, DOCK_TOP - DOCK_BOTTOM);
            sidebar->setMaximumSize(VECTOR_2D_SCREEN_SIZE - 160.0f, DOCK_TOP - DOCK_BOTTOM);
            bottomPanel->setMaximumSize(VECTOR_2D_SCREEN_SIZE, DOCK_TOP - DOCK_BOTTOM - MIN_WORKSPACE_HEIGHT);
            window.addUiWindow(sidebar);
            window.addUiWindow(bottomPanel);
            sidebar->setOnResize([this](const DockedPanel &panel) {
                auto rect = bottomPanel->getRect();
                rect.x = panel.getRect().x + panel.getWidth();
                rect.width = VECTOR_2D_SCREEN_SIZE - rect.x;
                bottomPanel->setRect(rect);
            });
            bottomPanel->setOnResize([this](const DockedPanel &) { resizeSourceArea(); });
            const auto dimensions = preferences.getDockedPanelDimensions(
                {DEFAULT_SIDEBAR_WIDTH, DEFAULT_BOTTOM_HEIGHT});
            sidebar->setWidth(dimensions.sidebarWidth);
            bottomPanel->setHeight(dimensions.bottomHeight);
            sidebar->setOnResizeFinished(
                [this](const DockedPanel &panel) { preferences.setSidebarWidth(panel.getWidth()); });
            bottomPanel->setOnResizeFinished(
                [this](const DockedPanel &panel) { preferences.setBottomPanelHeight(panel.getHeight()); });
            bottomPanel->show();
            sourceArea = std::make_shared<ui::Window>(sourceAreaRect());
            window.addUiWindow(sourceArea);
            subscriptions.subscribe(OPEN_SOURCE_FILE, [this](const auto &event) {
                if (event.windowId == window.id) {
                    openSource(event.payload, 0);
                }
            });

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
        static constexpr float DOCK_BOTTOM{30.0f};
        static constexpr float DOCK_TOP{VECTOR_2D_SCREEN_SIZE - 38.0f};
        static constexpr float DEFAULT_SIDEBAR_WIDTH{360.0f};
        static constexpr float DEFAULT_BOTTOM_HEIGHT{210.0f};
        static constexpr float MIN_WORKSPACE_HEIGHT{140.0f};

        Theme theme;
        NativeWindow window;
        Context context;
        StatusBar statusBar;
        Preferences preferences;
        std::shared_ptr<DockedPanel> sidebar;
        std::shared_ptr<BottomPanel> bottomPanel;
        std::filesystem::path projectDirectory;
        MainToolBar mainToolBar;
        std::shared_ptr<ui::Window> sourceArea;
        std::map<std::filesystem::path, std::shared_ptr<TextEditor>> sourceEditors;
        std::shared_ptr<TextEditor> currentSource;
        EventSubscriptions subscriptions;

        Rect sourceAreaRect() const {
            const auto x = sidebar->getRect().x + sidebar->getWidth();
            const auto y = bottomPanel->getRect().y + bottomPanel->getHeight();
            return {x, y, VECTOR_2D_SCREEN_SIZE - x, DOCK_TOP - y};
        }

        void resizeSourceArea() {
            if (sourceArea) {
                sourceArea->setRect(sourceAreaRect());
            }
        }

        void showProject(const std::filesystem::path &directory) {
            sidebar->setContent(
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
            const auto path = file.lexically_normal();
            auto found = sourceEditors.find(path);
            if (found == sourceEditors.end()) {
                std::error_code error;
                if (!std::filesystem::is_regular_file(path, error)) {
                    showOpenSourceError(path);
                    return;
                }
                std::ifstream input{path, std::ios::binary};
                if (!input) {
                    showOpenSourceError(path);
                    return;
                }
                std::string text{std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
                if (input.bad() || text.contains('\0')) {
                    showOpenSourceError(path);
                    return;
                }
                auto editor = std::make_shared<TextEditor>();
                const auto filename = path.filename().u8string();
                editor->setFileName({filename.begin(), filename.end()});
                editor->setText(text);
                editor->setVisible(false);
                sourceArea->add(editor, ui::Alignment::FILL);
                found = sourceEditors.emplace(path, std::move(editor)).first;
            }
            if (currentSource != found->second) {
                if (currentSource) {
                    currentSource->setVisible(false);
                }
                currentSource = found->second;
                currentSource->setVisible(true);
            }
            sourceArea->show();
            currentSource->setFocus();
            if (line > 0) {
                currentSource->goToLine(line);
            }
        }

        void showOpenSourceError(const std::filesystem::path &file) {
            const auto filename = file.filename().u8string();
            const auto dialog = std::make_shared<ui::ModalDialog>(
                std::string{filename.begin(), filename.end()},
                std::vector<std::string>{_T("git_close")},
                800.0f,
                180.0f);
            dialog->add(*sidebar);
            auto &box = dialog->getDialog();
            box.setCancelButton(0);
            box.getContent().create<ui::Text>(ui::Alignment::FILL, _T("git_open_failed"));
            dialog->subscribe(ui::UIEvent::OnSelectItem, box.id, [weak = std::weak_ptr{dialog}](const auto &) {
                if (const auto current = weak.lock()) {
                    current->close();
                }
            });
            dialog->show();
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
