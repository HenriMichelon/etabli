export module etabli.ui.core:native_window;

import :fwd;

import std;
import vireo;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.resources.unique;
export import etabli.window_backend;
export import etabli.window_handles;

export namespace etabli {
    class NativeWindow : public UniqueResource {
    public:
        NativeWindow(
            const std::string &title,
            int width,
            int height,
            WindowSystem system = WindowSystem::automatic);
        ~NativeWindow();

        NativeWindow(const NativeWindow &) = delete;
        NativeWindow &operator=(const NativeWindow &) = delete;

        std::optional<NativeWindowEvent> pollEvent();
        NativeWindowEvent waitEvent();
        WindowHandles handles() const;
        bool isOpen() const { return static_cast<bool>(backend); }
        void close();
        void setMouseCursor(MouseCursor cursor);

        void configureUi(
            const vireo::Vireo &device,
            vireo::ImageFormat format);
        void drawUi(vireo::CommandList &commands);
        void resizeUi(const vireo::Extent &extent);
        bool dispatchUiEvent(const NativeWindowEvent &event);
        KeyModifiers getInputModifiers() const { return inputModifiers; }
        std::shared_ptr<ui::Window> addUiWindow(const std::shared_ptr<ui::Window> &window);
        std::shared_ptr<ui::Window> createUiWindow(const Rect &rect);
        void removeUiWindow(const std::shared_ptr<ui::Window> &window);
        std::shared_ptr<ui::Window> findUiWindow(const std::string &name) const;

    private:
        friend class ui::Window;

        struct UiState;

        std::unique_ptr<WindowBackend> backend;
        std::shared_ptr<UiState> uiState;
        bool (*handleUiEvent)(
            NativeWindow &,
            const NativeWindowEvent &) = nullptr;
        WindowSize clientSize{};
        bool closing = false;
        KeyModifiers inputModifiers{};

        bool processUiEvent(const NativeWindowEvent &event);
        void detachUi();

        void updateUiModalWindow();
        void setUiFocusedWindow(const std::shared_ptr<ui::Window> &window);
        float getUiDefaultFontScale() const;
        ui::Style &getUiDefaultStyle() const;
        Vector2DRenderer &getUiRenderer() const;
    };
}
