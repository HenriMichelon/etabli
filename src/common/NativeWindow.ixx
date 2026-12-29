export module etabli.ui.core:native_window;

import :fwd;

import std;
import vireo;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.resources.unique;
export import etabli.window_backend;
import etabli.window_event;
export import etabli.window_handles;

export namespace etabli {
    enum class NativeWindowMode {
        NORMAL,
        MAXIMIZED,
        FULLSCREEN,
    };

    struct UiRendererConfiguration {
        std::array<float, 4> clearColor{0.032f, 0.036f, 0.045f, 1.0f};
        float canvasHeight = VECTOR_2D_SCREEN_SIZE;
    };

    struct SwapChainConfiguration {
        vireo::ImageFormat format = vireo::ImageFormat::B8G8R8A8_SRGB;
        vireo::PresentMode presentMode = vireo::PresentMode::VSYNC;
        std::uint32_t framesInFlight = 1;
    };

    struct NativeWindowConfiguration {
        std::string title = "Etabli";
        WindowSize size{800, 600};
        NativeWindowMode mode = NativeWindowMode::NORMAL;
        WindowSystem system = WindowSystem::automatic;
        bool withUi = true;
        UiRendererConfiguration rendererConfiguration;
        SwapChainConfiguration swapChainConfiguration;
        std::filesystem::path iconPath;
        std::string appId;
        bool stackUiWindows = false;
        NativeWindowRole role = NativeWindowRole::TOPLEVEL;
    };

    class NativeWindow : public UniqueResource {
    public:
        NativeWindow(const NativeWindowConfiguration &configuration);
        NativeWindow(
            const std::string &title,
            int width,
            int height,
            WindowSystem system = WindowSystem::automatic,
            bool withUi = true);
        ~NativeWindow();

        NativeWindow(const NativeWindow &) = delete;
        NativeWindow &operator=(const NativeWindow &) = delete;

        std::optional<NativeWindowEvent> pollEvent();
        NativeWindowEvent waitEvent();
        WindowHandles handles() const;
        bool isOpen() const { return static_cast<bool>(backend); }
        void close();
        std::uint32_t getLastInputTimestamp() const;
        const std::string &getAppId() const { return appId; }
        void requestClipboardText(std::function<void(std::string)> receive);
        void setClipboardText(std::string text);
        void setMouseCursor(MouseCursor cursor);

        void renderUi();
        bool dispatchUiEvent(const NativeWindowEvent &event);
        KeyModifiers getInputModifiers() const { return inputModifiers; }
        std::shared_ptr<ui::Window> addUiWindow(const std::shared_ptr<ui::Window> &window);
        std::shared_ptr<ui::Window> createUiWindow(const Rect &rect);
        std::shared_ptr<ui::Window> getUiFocusedWindow() const;
        void activateUiWindow(const std::shared_ptr<ui::Window> &window);
        void removeUiWindow(const std::shared_ptr<ui::Window> &window);
        std::shared_ptr<ui::Window> findUiWindow(const std::string &name) const;
        float getUiDefaultFontScale() const;
        void setUiDefaultFontScale(float scale);
        void setUiDefaultFontSdfThreshold(float threshold);
        void setUiDefaultFontSdfEdgeWidth(float width);
        void setUiDefaultStyle(const std::shared_ptr<ui::Style> &style);

    private:
        friend class ui::Window;

        struct UiState;

        std::unique_ptr<WindowBackend> backend;
        std::shared_ptr<UiState> uiState;
        WindowSize clientSize{};
        std::string appId;
        bool closing = false;
        KeyModifiers inputModifiers{};

        void openBackend(const NativeWindowConfiguration &configuration);
        void configureUi(const NativeWindowConfiguration &configuration);
        void drawUi(vireo::CommandList &commands);
        void resizeUi(const vireo::Extent &extent);
        bool processUiEvent(const NativeWindowEvent &event);
        void detachUi();

        void updateUiModalWindow();
        void setUiFocusedWindow(const std::shared_ptr<ui::Window> &window);
        ui::Style &getUiDefaultStyle() const;
        Vector2DRenderer &getUiRenderer() const;
    };
}
