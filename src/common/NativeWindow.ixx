/*
 * GNU LGPL v3 with AI Restrictions
 * Copyright (c) 2026-present, Henri Michelon
 *
 * This software is licensed under the GNU Lesser General Public
 * License version 3 (LGPL v3), with additional restrictions
 * prohibiting its use for training or improving artificial
 * intelligence and machine learning systems.
 *
 * Commercial use, modification, and redistribution are permitted,
 * subject to the terms and conditions of the license.
 *
 * This software is provided "AS IS", without warranty of any kind.
 *
 * See the LICENSE file at the root of this repository for
 * the complete license terms and conditions.
 */

export module etabli.ui.core:native_window;

import :fwd;

import std;
import vireo;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.resources.unique;
export import etabli.window_backend;
import etabli.window_event;
export import etabli.window_handles;

export namespace etabli {
    class NativeWindow;
    inline constexpr Event<std::weak_ptr<ui::Window>> UI_WINDOW_FOCUSED{};

    enum class NativeWindowMode {
        NORMAL,
        MAXIMIZED,
        FULLSCREEN,
    };

    struct UiRendererConfiguration {
        std::array<float, 4> clearColor{0.032f, 0.036f, 0.045f, 1.0f};
        float canvasHeight = VECTOR_2D_SCREEN_SIZE;
        float canvasUnitsPerPixel = 0.0f;
        float canvasWidthUnitsPerPixel = 0.0f;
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
        NativeWindow *popupParent = nullptr;
        Rect popupAnchor;
        bool paceWaylandFrames = false;
        bool resizable = true;
        bool trackPosition = false;
        std::optional<WindowPosition> initialPosition;
        std::optional<WindowHandles> externalSurface;
        bool handleAltF4AsKey = false;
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
        static SessionLockResult requestSessionLock();
        void setScreenshotShortcut(
            std::size_t slot,
            unsigned code,
            char32_t symbol,
            unsigned modifiers);
        bool takeScreenshotShortcut();
        std::optional<std::string> getScreenshotWindows();
        bool isOpen() const { return static_cast<bool>(backend); }
        void close();
        bool supportsLayerPopup() const { return role == NativeWindowRole::TOP_BAR; }
        void setBarAtBottom(bool bottom) {
            if (backend && role == NativeWindowRole::TOP_BAR) {
                backend->setBarAtBottom(bottom);
            }
        }
        NativeWindow *showLayerPopup(
            const std::shared_ptr<ui::Window> &content,
            const Rect &anchor,
            WindowSize size,
            Point2D canvasUnitsPerPixel = {
                0.0f,
                1.0f});
        NativeWindow *getLayerPopup();
        void resizeLayerPopup(WindowSize size) {
            if (layerPopup && layerPopup->backend) {
                layerPopup->backend->resizePopup(size);
            }
        }
        std::optional<std::uint64_t> getSessionToplevelRevision() const {
            return backend ? backend->getSessionToplevelRevision() : std::nullopt;
        }
        std::vector<SessionToplevel> getSessionToplevels() const {
            return backend ? backend->getSessionToplevels() : std::vector<SessionToplevel>{};
        }
        void activateSessionToplevel(std::uint64_t id) {
            if (backend) {
                backend->activateSessionToplevel(id);
            }
        }
        WindowSize getClientSize() const { return clientSize; }
        void activateFrom(NativeWindow &source) {
            if (backend && source.backend) {
                backend->activateFrom(*source.backend);
            }
        }
        void setTitle(const std::string &title);
        bool setDecorationActions(
            bool listView,
            WindowDecorationHandler handler) {
            return backend && backend->setDecorationActions(listView, std::move(handler));
        }
        void updateDecorationListView(bool listView) {
            if (backend) {
                backend->updateDecorationListView(listView);
            }
        }
        void updateDecorationSummary(const std::string &summary) {
            if (backend) {
                backend->updateDecorationSummary(summary);
            }
        }
        bool canResizeFromBottomRight() const { return backend && backend->canResizeFromBottomRight(); }
        bool beginResizeFromBottomRight() { return backend && backend->beginResizeFromBottomRight(); }
        std::optional<WindowPosition> getNormalPosition() const {
            return backend ? backend->getNormalPosition() : std::nullopt;
        }
        bool isMaximized() const { return backend && backend->isMaximized(); }
        void setCloseRequestHandler(std::function<void()> handler) { closeRequest = std::move(handler); }
        bool handleCloseRequest() {
            if (!closeRequest) {
                return false;
            }
            closeRequest();
            return true;
        }
        std::uint32_t getLastInputTimestamp() const;
        const std::string &getAppId() const { return appId; }
        void requestClipboardText(std::function<void(std::string)> receive);
        void setClipboardText(std::string text);
        void setMouseCursor(MouseCursor cursor);
        void setMouseCursorOverride(std::optional<MouseCursor> cursor);

        void renderUi();
        bool dispatchUiEvent(const NativeWindowEvent &event);
        KeyModifiers getInputModifiers() const { return inputModifiers; }
        std::shared_ptr<ui::Window> addUiWindow(const std::shared_ptr<ui::Window> &window);
        void fitUiWindowToCanvas(const std::shared_ptr<ui::Window> &window);
        std::shared_ptr<ui::Window> createUiWindow(const Rect &rect);
        std::shared_ptr<ui::Window> getUiFocusedWindow() const;
        std::vector<std::shared_ptr<ui::Window>> getUiCycleWindows(const ui::Window &background) const;
        void activateUiWindow(const std::shared_ptr<ui::Window> &window);
        void removeUiWindow(const std::shared_ptr<ui::Window> &window);
        std::shared_ptr<ui::Window> findUiWindow(const std::string &name) const;
        float getUiDefaultFontScale() const;
        void setUiDefaultFontScale(float scale);
        void setUiModifiedDragHandler(
            std::function<bool(
                ui::Window &,
                MouseButton,
                float,
                float)> handler);
        void setUiDefaultFontSdfThreshold(float threshold);
        void setUiDefaultFontSdfEdgeWidth(float width);
        void setUiDefaultStyle(const std::shared_ptr<ui::Style> &style);
        void enableUiWebLinkDrops();
        bool cancelUiFileDrag();

    private:
        friend class ui::Window;

        struct UiState;

        std::unique_ptr<WindowBackend> backend;
        std::shared_ptr<UiState> uiState;
        WindowSize clientSize{};
        std::string appId;
        NativeWindowRole role;
        std::unique_ptr<NativeWindow> layerPopup;
        std::weak_ptr<ui::Window> popupContent;
        SwapChainConfiguration swapChainConfiguration;
        std::function<void()> closeRequest;
        bool closing = false;
        KeyModifiers inputModifiers{};
        MouseCursor mouseCursor = MouseCursor::arrow;
        std::optional<MouseCursor> mouseCursorOverride;
        std::optional<MouseCursor> fileDragCursor;

        void openBackend(const NativeWindowConfiguration &configuration);
        void configureUi(const NativeWindowConfiguration &configuration);
        void drawUi(vireo::CommandList &commands);
        void resizeUi(const vireo::Extent &extent);
        bool processUiEvent(const NativeWindowEvent &event);
        void setFileDragCursor(std::optional<MouseCursor> cursor);
        void detachUi();

        void updateUiModalWindow();
        void setUiFocusedWindow(const std::shared_ptr<ui::Window> &window);
        ui::Style &getUiDefaultStyle() const;
        Vector2DRenderer &getUiRenderer() const;
    };
}
