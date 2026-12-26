export module etabli.edit.window;

import std;
import etabli.edit.context;
import etabli.edit.main_tool_bar;
import etabli.edit.status_bar;
import etabli.edit.ui.panel.filesystems;
import etabli.edit.ui.theme;
import etabli.geometry_2d;
import etabli.native_window;
import etabli.renderers.vector_2d;
import etabli.ui.core;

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
              mainToolBar{
                  context,
                  theme} {
            std::error_code error;
            const auto root = std::filesystem::current_path(error);
            const auto sidebar = window.createUiWindow(Rect{0.0f, 30.0f, 360.0f, VECTOR_2D_SCREEN_SIZE - 68.0f});
            sidebar->setWidget(std::make_shared<FileSystemsPanel>(theme, context.tooltipManager, root));
            sidebar->show();
        }

        NativeWindow &getNativeWindow() { return window; }

    private:
        Theme theme;
        NativeWindow window;
        Context context;
        StatusBar statusBar;
        MainToolBar mainToolBar;
    };
}
