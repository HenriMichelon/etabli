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

module etabli.ui.core;

import :style;

import std;
import etabli.web_link;
import vireo;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.resources.unique;
import etabli.window_backend;
import etabli.window_event;
import etabli.window_handles;
import etabli.resources.font;
import etabli.ui.default_font;
import etabli.ui.event;

namespace etabli {
    struct UiPresentation {
        std::shared_ptr<vireo::SwapChain> swapChain;
        std::shared_ptr<vireo::SubmitQueue> queue;
        std::shared_ptr<vireo::Fence> fence;
        std::shared_ptr<vireo::CommandAllocator> allocator;
        std::shared_ptr<vireo::CommandList> commands;
        vireo::RenderingConfiguration rendering;
        vireo::Extent requestedExtent;
        vireo::Extent renderedExtent;
    };

    struct FileDrag {
        std::weak_ptr<ui::Window> source;
        std::vector<std::filesystem::path> paths;
        std::any payload;
        float x;
        float y;
        KeyModifiers pressModifiers;
        bool started{};
        bool native{};
    };

    struct NativeWindow::UiState {
        inline static std::weak_ptr<FileDrag> nativeFileDrag;
        std::shared_ptr<FileDrag> fileDrag;
        Vector2DRenderer renderer;
        UiPresentation presentation;
        std::shared_ptr<Font> defaultFont;
        std::shared_ptr<ui::Style> defaultStyle;
        std::recursive_mutex windowsMutex;
        std::list<std::shared_ptr<ui::Window>> windows;
        std::list<std::shared_ptr<ui::Window>> windowsInOpeningOrder;
        std::list<std::shared_ptr<ui::Window>> mouseMoveWindows;
        std::set<std::shared_ptr<ui::Window>> removedWindows;
        std::shared_ptr<ui::Window> focusedWindow;
        std::shared_ptr<ui::Window> modalWindow;
        std::weak_ptr<ui::Window> pointerWindow;
        std::weak_ptr<ui::Window> canvasWindow;
        std::function<bool(ui::Window &, MouseButton, float, float)> modifiedDragHandler;
        MouseButton modifiedDragButton{MouseButton::unknown};
        const float canvasUnitsPerPixel;
        const float canvasWidthUnitsPerPixel;
        bool stackWindows = false;
        float defaultFontScale = 0.7f;
        std::uint32_t buttons = 0;

        std::shared_ptr<ui::Window> hitWindow(
            float x,
            float y) const {
            const auto hits = [&](const auto &window) {
                return window->isVisible() && !window->isClosing() && !removedWindows.contains(window) &&
                       window->getRect().contains(x, y);
            };
            if (modalWindow && modalWindow->isVisible()) {
                return hits(modalWindow) ? modalWindow : nullptr;
            }
            if (stackWindows) {
                const auto topmostFirst = windows | std::views::reverse;
                const auto hit = std::ranges::find_if(topmostFirst, hits);
                return hit == topmostFirst.end() ? nullptr : *hit;
            }
            const auto hit = std::ranges::find_if(windows, hits);
            return hit == windows.end() ? nullptr : *hit;
        }

        UiState(
            const vireo::Vireo &device,
            UiPresentation presentation,
            const UiRendererConfiguration &configuration)
            : renderer{
                  device,
                  presentation.swapChain->getFormat(),
                  configuration.canvasHeight},
              presentation{std::move(presentation)},
              defaultFont{ui::createDefaultFont()},
              defaultStyle{ui::Style::create()},
              canvasUnitsPerPixel{configuration.canvasUnitsPerPixel},
              canvasWidthUnitsPerPixel{configuration.canvasWidthUnitsPerPixel} {}
    };

    void NativeWindow::configureUi(const NativeWindowConfiguration &configuration) {
        const auto native = handles();
        const auto configuredSize = backend->getConfiguredSize();
        if (native.system == WindowSystem::wayland && !configuredSize) {
            throw std::runtime_error("Wayland window closed before its initial configuration");
        }
        clientSize = configuredSize.value_or(clientSize);
        const vireo::Extent extent{
            static_cast<std::uint32_t>(clientSize.width),
            static_cast<std::uint32_t>(clientSize.height)};

        vireo::PlatformWindowHandle windowHandle;
        auto presentationSystem = vireo::PresentationSystem::DEFAULT;
        switch (native.system) {
        case WindowSystem::x11:
            presentationSystem = vireo::PresentationSystem::X11;
            windowHandle = vireo::X11WindowHandle{native.connection, native.x11Window, extent.width, extent.height};
            break;
        case WindowSystem::wayland:
            presentationSystem = vireo::PresentationSystem::WAYLAND;
            windowHandle = vireo::WaylandWindowHandle{native.connection, native.window, extent.width, extent.height};
            break;
        case WindowSystem::win32:
            windowHandle = static_cast<vireo::PlatformWindowPointer>(native.window);
            break;
        case WindowSystem::automatic:
            throw std::logic_error("UI presentation requires a native window handle");
        }

        const auto &device = ctx().getVireo(presentationSystem);
        auto queue = device.createSubmitQueue(vireo::CommandType::GRAPHIC, "UI presentation");
        const auto &swapChainConfiguration = configuration.swapChainConfiguration;
        auto swapChain = device.createSwapChain(
            swapChainConfiguration.format,
            queue,
            windowHandle,
            swapChainConfiguration.presentMode,
            swapChainConfiguration.framesInFlight);
        auto fence = device.createFence(true, "UI frame");
        auto allocator = device.createCommandAllocator(vireo::CommandType::GRAPHIC);
        auto commands = allocator->createCommandList();
        const auto swapExtent = swapChain->getExtent();
        const auto &[red, green, blue, alpha] = configuration.rendererConfiguration.clearColor;
        vireo::RenderingConfiguration rendering{
            .colorRenderTargets = {
                {.swapChain = swapChain, .clear = true, .clearValue = {.color = {red, green, blue, alpha}}}}};

        uiState = std::make_shared<UiState>(
            device,
            UiPresentation{
                .swapChain = std::move(swapChain),
                .queue = std::move(queue),
                .fence = std::move(fence),
                .allocator = std::move(allocator),
                .commands = std::move(commands),
                .rendering = std::move(rendering),
                .requestedExtent = extent,
                .renderedExtent = swapExtent},
            configuration.rendererConfiguration);
        uiState->stackWindows = configuration.stackUiWindows;
        resizeUi(swapExtent);
    }

    void NativeWindow::renderUi() {
        if (!uiState || clientSize.width <= 0 || clientSize.height <= 0 || !backend->isFrameReady()) {
            return;
        }
        auto &presentation = uiState->presentation;
        auto &swapChain = presentation.swapChain;
        const vireo::Extent extent{
            static_cast<std::uint32_t>(clientSize.width),
            static_cast<std::uint32_t>(clientSize.height)};
        if (extent.width != presentation.requestedExtent.width ||
            extent.height != presentation.requestedExtent.height) {
            swapChain->setWindowExtent(extent);
            swapChain->recreate();
            presentation.requestedExtent = extent;
        }
        if (!swapChain->acquire(presentation.fence)) {
            return;
        }

        const auto swapExtent = swapChain->getExtent();
        if (swapExtent.width != presentation.renderedExtent.width ||
            swapExtent.height != presentation.renderedExtent.height) {
            resizeUi(swapExtent);
            presentation.renderedExtent = swapExtent;
        }
        presentation.allocator->reset();
        auto &commands = *presentation.commands;
        commands.begin();
        commands.barrier(swapChain, vireo::ResourceState::UNDEFINED, vireo::ResourceState::RENDER_TARGET_COLOR);
        commands.beginRendering(presentation.rendering);
        commands.setViewport({static_cast<float>(swapExtent.width), static_cast<float>(swapExtent.height)});
        commands.setScissors({swapExtent.width, swapExtent.height});
        drawUi(commands);
        commands.endRendering();
        commands.barrier(swapChain, vireo::ResourceState::RENDER_TARGET_COLOR, vireo::ResourceState::PRESENT);
        commands.end();
        presentation.queue->submit(presentation.fence, swapChain, {presentation.commands});
        backend->requestNextFrame();
        swapChain->present();
        swapChain->nextFrameIndex();
    }

    NativeWindow *NativeWindow::showLayerPopup(
        const std::shared_ptr<ui::Window> &content,
        const Rect &anchor,
        WindowSize size,
        Point2D canvasUnitsPerPixel) {
        if (!supportsLayerPopup()) {
            throw std::logic_error("Popup requires a Wayland bar");
        }
        if (layerPopup) {
            return nullptr;
        }
        const auto canvasHeight = uiState->renderer.getCanvasHeight();
        const auto scaleX = static_cast<float>(clientSize.width) / uiState->renderer.getCanvasWidth();
        const auto scaleY = static_cast<float>(clientSize.height) / canvasHeight;
        auto popup = std::make_unique<NativeWindow>(NativeWindowConfiguration{
            .size = size,
            .system = WindowSystem::wayland,
            .rendererConfiguration =
                {.canvasUnitsPerPixel = canvasUnitsPerPixel.y, .canvasWidthUnitsPerPixel = canvasUnitsPerPixel.x},
            .swapChainConfiguration = swapChainConfiguration,
            .stackUiWindows = true,
            .role = NativeWindowRole::POPUP,
            .popupParent = this,
            .popupAnchor =
                {anchor.x * scaleX,
                 (canvasHeight - anchor.y - anchor.height) * scaleY,
                 anchor.width * scaleX,
                 anchor.height * scaleY},
        });
        popup->uiState->defaultFont = uiState->defaultFont;
        popup->setUiDefaultStyle(uiState->defaultStyle);
        popup->setUiDefaultFontScale(getUiDefaultFontScale());
        popup->fitUiWindowToCanvas(content);
        popup->addUiWindow(content);
        popupContent = content;
        layerPopup = std::move(popup);
        return layerPopup.get();
    }

    NativeWindow *NativeWindow::getLayerPopup() {
        const auto content = popupContent.lock();
        if (layerPopup && (!layerPopup->isOpen() || !content || content->isClosing())) {
            layerPopup.reset();
            popupContent.reset();
        }
        return layerPopup.get();
    }

    void NativeWindow::detachUi() {
        if (!uiState) {
            return;
        }
        uiState->presentation.swapChain->waitIdle();
        auto lock = std::lock_guard(uiState->windowsMutex);
        auto windows = std::move(uiState->windows);
        std::exception_ptr error;
        for (const auto &window : windows) {
            try {
                window->_eventDetach();
            } catch (...) {
                window->nativeWindow = nullptr;
                if (!error) error = std::current_exception();
            }
        }
        if (error) {
            std::rethrow_exception(error);
        }
    }

    void NativeWindow::resizeUi(const vireo::Extent &extent) {
        if (!uiState) {
            return;
        }
        auto lock = std::lock_guard(uiState->windowsMutex);
        uiState->renderer.resize(
            extent,
            clientSize.height * uiState->canvasUnitsPerPixel,
            clientSize.width * uiState->canvasWidthUnitsPerPixel);
        if (const auto window = uiState->canvasWindow.lock()) {
            fitUiWindowToCanvas(window);
        }
        for (const auto &window : uiState->windows) {
            window->_eventAspectRatioChanged();
        }
    }

    void NativeWindow::fitUiWindowToCanvas(const std::shared_ptr<ui::Window> &window) {
        const auto height = uiState->renderer.getCanvasHeight();
        const auto width = uiState->renderer.getCanvasWidth();
        uiState->canvasWindow = window;
        window->setMaximumSize(width, height);
        window->setRect({0.0f, 0.0f, width, height});
    }

    std::shared_ptr<ui::Window> NativeWindow::createUiWindow(const Rect &rect) {
        return addUiWindow(std::make_shared<ui::Window>(rect));
    }

    void NativeWindow::setUiModifiedDragHandler(
        std::function<bool(
            ui::Window &,
            MouseButton,
            float,
            float)> handler) {
        auto lock = std::lock_guard(uiState->windowsMutex);
        uiState->modifiedDragHandler = std::move(handler);
    }

    void NativeWindow::setUiDefaultFontScale(float scale) {
        auto lock = std::lock_guard(uiState->windowsMutex);
        uiState->defaultFontScale = scale;
        for (const auto &window : uiState->windows) {
            window->_eventFontChanged();
            window->refresh();
        }
    }
    void NativeWindow::setUiDefaultFontSdfThreshold(const float threshold) {
        uiState->defaultFont->setOutlineThreshold(threshold);
    }

    void NativeWindow::setUiDefaultFontSdfEdgeWidth(const float width) { uiState->defaultFont->setSdfEdgeWidth(width); }

    void NativeWindow::setUiDefaultStyle(const std::shared_ptr<ui::Style> &style) {
        auto lock = std::lock_guard(uiState->windowsMutex);
        uiState->defaultStyle = style;
        if (backend) {
            backend->setCursorSet(style->getCursorSet());
        }
        for (const auto &window : uiState->windows) {
            window->refresh();
        }
    }

    float NativeWindow::getUiDefaultFontScale() const { return uiState->defaultFontScale; }
    ui::Style &NativeWindow::getUiDefaultStyle() const { return *uiState->defaultStyle; }
    Vector2DRenderer &NativeWindow::getUiRenderer() const { return uiState->renderer; }

    void NativeWindow::drawUi(vireo::CommandList &commands) {
        if (!uiState) {
            return;
        }
        auto lock = std::lock_guard(uiState->windowsMutex);
        uiState->renderer.beginDraw();
        // Keep removals queued while lifecycle callbacks run.
        auto removed = uiState->removedWindows;
        bool restoreFocus = false;
        for (const auto &window : removed) {
            if (window->isVisible()) {
                window->_eventHide();
            }
            if (uiState->mouseMoveWindows.remove(window) != 0) {
                window->clearMouseHover();
            }
            window->clearFocusedWidget();
            window->_eventDetach();
            uiState->windows.remove(window);
            uiState->windowsInOpeningOrder.remove(window);
            uiState->removedWindows.erase(window);
            if (uiState->focusedWindow == window) {
                uiState->focusedWindow = nullptr;
                restoreFocus = true;
            }
        }
        if (uiState->modalWindow && removed.contains(uiState->modalWindow)) {
            updateUiModalWindow();
        }
        removed.clear();
        for (const auto &window : uiState->windows) {
            if (window->isVisibilityChanged()) {
                window->commitVisibility();
                if (window->isVisible()) {
                    window->_eventShow();
                    if (window->isModal()) {
                        uiState->modalWindow = window;
                        setUiFocusedWindow(window);
                    }
                } else {
                    window->_eventHide();
                    window->clearFocusedWidget();
                    if (uiState->focusedWindow == window) {
                        uiState->focusedWindow = nullptr;
                    }
                    if (uiState->modalWindow == window) {
                        updateUiModalWindow();
                    }
                }
            }
        }
        if (restoreFocus && uiState->stackWindows && !uiState->focusedWindow) {
            const auto windows = uiState->windowsInOpeningOrder | std::views::reverse;
            const auto previous = std::ranges::find_if(windows, [&](const auto &window) {
                return window->isVisible() && !uiState->removedWindows.contains(window);
            });
            if (previous != windows.end()) {
                const auto window = *previous;
                activateUiWindow(window);
                if (!window->getFocusedWidget() && window->shouldFocusFirstWidgetOnRestore()) {
                    window->focusNextWidget();
                }
            }
        }
        std::uint32_t highestLayer = ui::Window::MODAL_LAYER - 1;
        for (const auto &window : uiState->windows) {
            if (!window->isModal()) {
                if (uiState->stackWindows && window->isVisible()) {
                    highestLayer = window->draw(highestLayer + 1);
                } else {
                    highestLayer = std::max(highestLayer, window->draw(0));
                }
            }
        }
        for (const auto &window : uiState->windows) {
            if (window->isModal() && window->isVisible()) {
                highestLayer = window->draw(highestLayer + 1);
            }
        }
        uiState->renderer.render(commands);
    }

    std::shared_ptr<ui::Window> NativeWindow::addUiWindow(const std::shared_ptr<ui::Window> &window) {
        if (!uiState || closing) {
            throw std::logic_error("Configure the native window UI before attaching a UI window");
        }
        if (!window || window->isAttached()) {
            throw std::invalid_argument("A UI window must exist and be detached before attachment");
        }
        {
            auto lock = std::lock_guard(uiState->windowsMutex);
            uiState->windows.push_back(window);
            if (uiState->stackWindows) {
                uiState->windowsInOpeningOrder.push_back(window);
            }
            window->defaultFont = uiState->defaultFont;
            window->attach(this);
        }
        window->_eventAttach();
        if (window->isModal()) {
            uiState->modalWindow = window;
            setUiFocusedWindow(window);
        }
        window->onAttach();
        if (window->isVisible()) {
            window->_eventShow();
        }
        return window;
    }

    std::shared_ptr<ui::Window> NativeWindow::getUiFocusedWindow() const {
        if (!uiState) {
            return {};
        }
        auto lock = std::lock_guard(uiState->windowsMutex);
        const auto &focused = uiState->focusedWindow;
        if (!focused || !focused->isVisible() || uiState->removedWindows.contains(focused)) {
            return {};
        }
        return focused;
    }

    std::vector<std::shared_ptr<ui::Window>> NativeWindow::getUiCycleWindows(const ui::Window &background) const {
        std::vector<std::shared_ptr<ui::Window>> windows;
        if (!uiState || !uiState->stackWindows) {
            return windows;
        }
        auto lock = std::lock_guard(uiState->windowsMutex);
        for (const auto &window : uiState->windows | std::views::reverse) {
            if (window.get() != &background && window->isVisible() && !window->isClosing() &&
                !uiState->removedWindows.contains(window) &&
                (!uiState->modalWindow || uiState->modalWindow == window)) {
                windows.push_back(window);
            }
        }
        return windows;
    }

    void NativeWindow::activateUiWindow(const std::shared_ptr<ui::Window> &window) {
        if (!uiState || !window) {
            return;
        }
        auto lock = std::lock_guard(uiState->windowsMutex);
        const auto position = std::ranges::find(uiState->windows, window);
        if (!uiState->stackWindows || position == uiState->windows.end() || !window->isVisible() ||
            uiState->removedWindows.contains(window)) {
            return;
        }
        uiState->windows.splice(uiState->windows.end(), uiState->windows, position);
        if (!uiState->modalWindow || uiState->modalWindow == window) {
            setUiFocusedWindow(window);
        }
    }

    void NativeWindow::updateUiModalWindow() {
        uiState->modalWindow = nullptr;
        for (const auto &window : uiState->windows) {
            if (window->isModal() && window->isVisible()) {
                uiState->modalWindow = window;
            }
        }
        if (uiState->modalWindow != nullptr) {
            setUiFocusedWindow(uiState->modalWindow);
        }
    }

    void NativeWindow::removeUiWindow(const std::shared_ptr<ui::Window> &window) {
        if (uiState->fileDrag && uiState->fileDrag->source.lock() == window) {
            cancelUiFileDrag();
        }
        uiState->removedWindows.insert(window);
    }

    std::shared_ptr<ui::Window> NativeWindow::findUiWindow(const std::string &name) const {
        if (!uiState || name.empty()) return nullptr;
        for (const auto &window : uiState->windows) {
            if (window->getName() == name && !uiState->removedWindows.contains(window)) return window;
        }
        return nullptr;
    }

    bool NativeWindow::cancelUiFileDrag() {
        if (!uiState) {
            return false;
        }
        auto lock = std::lock_guard(uiState->windowsMutex);
        if (!uiState->fileDrag) {
            return false;
        }
        uiState->fileDrag.reset();
        setFileDragCursor(std::nullopt);
        uiState->pointerWindow.reset();
        uiState->buttons &= ~static_cast<std::uint32_t>(MouseButton::left);
        return true;
    }

    void NativeWindow::enableUiWebLinkDrops() {
        backend->setWebLinkDropHandler([this](const WebLink *link, double mouseX, double mouseY) {
            if (!uiState || clientSize.width <= 0 || clientSize.height <= 0) {
                return false;
            }
            auto lock = std::lock_guard(uiState->windowsMutex);
            if (uiState->modalWindow && uiState->modalWindow->isVisible()) {
                return false;
            }
            const auto x = static_cast<float>(mouseX) * uiState->renderer.getCanvasWidth() / clientSize.width;
            const auto y = (1.0f - static_cast<float>(mouseY) / clientSize.height) *
                           uiState->renderer.getCanvasHeight();
            if (const auto target = uiState->hitWindow(x, y)) {
                const auto &rect = target->getRect();
                return target->dropWebLink(link, x - rect.x, y - rect.y);
            }
            return false;
        });
    }

    bool NativeWindow::processUiEvent(const NativeWindowEvent &event) {
        using Type = NativeWindowEvent::Type;
        if (event.type == Type::resized || event.type == Type::closeRequested) {
            return false;
        }

        auto lock = std::lock_guard(uiState->windowsMutex);
        const auto modal = uiState->modalWindow;
        const auto modalVisible = modal && modal->isVisible();
        if (event.type == Type::fileDragCancelled) {
            cancelUiFileDrag();
            return true;
        }
        if (event.type == Type::textInput) {
            const auto focused = uiState->focusedWindow;
            return (focused && focused->isVisible() && focused->_eventTextInput(event.text)) || modalVisible;
        }
        if (event.type == Type::keyPressed || event.type == Type::keyReleased) {
            if (!modalVisible && (fileDragCursor == MouseCursor::dragMove || fileDragCursor == MouseCursor::dragCopy)) {
                setFileDragCursor(fileDragMouseCursor(true, event.key.modifiers.shift));
            }
            const auto focused = uiState->focusedWindow;
            if (focused && focused->isVisible()) {
                return (event.type == Type::keyPressed ? focused->_eventKeyDown(event.key)
                                                       : focused->_eventKeyUp(event.key.code)) ||
                       modalVisible;
            }
            return modalVisible;
        }

        if (clientSize.width <= 0 || clientSize.height <= 0) {
            return modalVisible;
        }
        const auto x = static_cast<float>(event.mouse.x) * uiState->renderer.getCanvasWidth() / clientSize.width;
        const auto y = (1.0f - static_cast<float>(event.mouse.y) / clientSize.height) *
                       uiState->renderer.getCanvasHeight();
        const auto hitWindow = [&] { return uiState->hitWindow(x, y); };
        const auto copy = event.mouse.modifiers.shift;
        const auto drop = [&](const std::shared_ptr<FileDrag> &drag,
                              bool perform) -> std::pair<bool, std::optional<MouseCursor>> {
            const auto source = drag ? drag->source.lock() : nullptr;
            const auto target = hitWindow();
            if (!source || !source->isAttached() || !source->isVisible() || source->isClosing() || !target ||
                target == source || modalVisible) {
                return {};
            }
            const auto &rect = target->getRect();
            const auto accepted = drag->payload.has_value()
                                      ? target->dropPayload(drag->payload, x - rect.x, y - rect.y, perform)
                                      : target->dropFiles(drag->paths, x - rect.x, y - rect.y, copy, perform);
            return {accepted, accepted ? target->getAcceptedDropCursor() : std::nullopt};
        };
        if (event.type == Type::fileDragMotion || event.type == Type::fileDragDrop) {
            const auto perform = event.type == Type::fileDragDrop;
            const auto drag = UiState::nativeFileDrag.lock();
            const auto [accepted, cursor] = drop(drag, false);
            backend->updateFileDrop(accepted, copy || cursor == MouseCursor::dragShortcut, perform, cursor);
            if (accepted && perform) {
                drop(drag, true);
            }
            return true;
        }
        const auto left = event.mouse.button == MouseButton::left;
        if (auto drag = uiState->fileDrag; drag && !drag->native) {
            const auto source = drag->source.lock();
            if (!source || !source->isAttached() || !source->isVisible() || source->isClosing() || modalVisible) {
                cancelUiFileDrag();
                return true;
            }
            if (event.type == Type::mouseMoved) {
                const auto dx = x - drag->x;
                const auto dy = y - drag->y;
                const auto threshold = source->getFileDragThreshold();
                if (!drag->started && dx * dx + dy * dy >= threshold * threshold) {
                    drag->started = true;
                    if (backend->startFileDrag(copy)) {
                        drag->native = true;
                        UiState::nativeFileDrag = drag;
                        uiState->pointerWindow.reset();
                        uiState->buttons &= ~static_cast<std::uint32_t>(MouseButton::left);
                        source->clearMouseHover();
                        return true;
                    }
                }
                if (drag->started) {
                    const auto [accepted, cursor] = drop(drag, false);
                    setFileDragCursor(cursor.value_or(fileDragMouseCursor(accepted, copy)));
                }
                return true;
            }
            if (left && event.type == Type::mouseButtonReleased) {
                if (drag->started) {
                    cancelUiFileDrag();
                    drop(drag, true);
                    ctx().events.push(ui::UIEvent::OnMouseUp, {.button = event.mouse.button, .x = x, .y = y}, id);
                    return true;
                }
                uiState->fileDrag.reset();
                if (hitWindow() == source) {
                    const auto &rect = source->getRect();
                    const auto releaseModifiers = std::exchange(inputModifiers, drag->pressModifiers);
                    source->_eventMouseDown(MouseButton::left, drag->x - rect.x, drag->y - rect.y);
                    inputModifiers = releaseModifiers;
                }
            }
        }
        const auto &modifiers = event.mouse.modifiers;
        if (left && event.type == Type::mouseButtonPressed && !uiState->fileDrag && !modalVisible && !modifiers.ctrl &&
            !modifiers.alt && !modifiers.super) {
            if (const auto source = hitWindow()) {
                const auto &rect = source->getRect();
                auto paths = source->getFileDragPaths(x - rect.x, y - rect.y);
                auto payload = source->getDragPayload(x - rect.x, y - rect.y);
                if (!paths.empty() || payload.has_value()) {
                    uiState->fileDrag = std::make_shared<FileDrag>(
                        FileDrag{source, std::move(paths), std::move(payload), x, y, modifiers});
                    uiState->buttons |= static_cast<std::uint32_t>(MouseButton::left);
                    uiState->pointerWindow = source;
                    setUiFocusedWindow(source);
                    return true;
                }
            }
        }
        const auto button = static_cast<std::uint32_t>(event.mouse.button);
        const auto modifiedDrag = uiState->modifiedDragButton != MouseButton::unknown;
        if (event.type == Type::mouseButtonPressed) {
            uiState->buttons |= button;
            ctx().events.push(ui::UIEvent::OnMouseDown, {.button = event.mouse.button, .x = x, .y = y}, id);
        } else if (event.type == Type::mouseButtonReleased) {
            uiState->buttons &= ~button;
            const auto endsModifiedDrag = modifiedDrag && event.mouse.button == uiState->modifiedDragButton;
            if (event.mouse.button == MouseButton::left || endsModifiedDrag) {
                ctx().events.push(ui::UIEvent::OnMouseUp, {.button = event.mouse.button, .x = x, .y = y}, id);
            }
            if (endsModifiedDrag) {
                uiState->modifiedDragButton = MouseButton::unknown;
                return true;
            }
        }

        if (event.type == Type::mouseMoved) {
            ctx().events.push(ui::UIEvent::OnMouseMove, {.buttonsState = uiState->buttons, .x = x, .y = y}, id);
            if (modifiedDrag) {
                return true;
            }
        }

        const auto beginModifiedDrag = [&](const std::shared_ptr<ui::Window> &target) {
            if (modifiedDrag || !event.mouse.modifiers.alt || !uiState->modifiedDragHandler ||
                (event.mouse.button != MouseButton::left && event.mouse.button != MouseButton::right)) {
                return false;
            }
            const auto &rect = target->getRect();
            if (!uiState->modifiedDragHandler(*target, event.mouse.button, x - rect.x, y - rect.y)) {
                return false;
            }
            uiState->modifiedDragButton = event.mouse.button;
            setUiFocusedWindow(target);
            return true;
        };

        if (uiState->stackWindows && !modalVisible) {
            const auto hovered = hitWindow();
            auto target = uiState->pointerWindow.lock();
            if (!target || !target->isVisible() || uiState->removedWindows.contains(target)) {
                target = hovered;
                uiState->pointerWindow.reset();
            }

            if (event.type == Type::mouseMoved) {
                for (const auto &previous : uiState->mouseMoveWindows) {
                    if (previous != target) {
                        previous->clearMouseHover();
                    }
                }
                uiState->mouseMoveWindows.clear();
                if (target) {
                    uiState->mouseMoveWindows.push_back(target);
                }
            }

            if (event.type == Type::mouseButtonReleased && event.mouse.button == MouseButton::left) {
                uiState->pointerWindow.reset();
            }
            if (!target) {
                return false;
            }

            const auto &rect = target->getRect();
            const auto localX = x - rect.x;
            const auto localY = y - rect.y;
            switch (event.type) {
            case Type::mouseMoved:
                target->_eventMouseMove(uiState->buttons, localX, localY);
                break;
            case Type::mouseButtonPressed:
                if (!uiState->pointerWindow.lock() && beginModifiedDrag(target)) {
                    return true;
                }
                if (event.mouse.button == MouseButton::left) {
                    uiState->pointerWindow = target;
                    setUiFocusedWindow(target);
                }
                target->_eventMouseDown(event.mouse.button, localX, localY);
                break;
            case Type::mouseButtonReleased:
                target->_eventMouseUp(event.mouse.button, localX, localY);
                break;
            case Type::mouseScrolled:
                if (event.mouse.scrollY > 0) {
                    target->_eventMouseDown(MouseButton::wheel, localX, localY);
                } else if (event.mouse.scrollY < 0) {
                    target->_eventMouseUp(MouseButton::wheel, localX, localY);
                }
                break;
            default:
                break;
            }
            return true;
        }

        std::list<std::shared_ptr<ui::Window>> hovered;
        auto consumed = false;
        for (const auto &window : uiState->windows) {
            if (consumed || !window->isVisible() || (modalVisible && window != modal)) {
                continue;
            }
            const auto &rect = window->getRect();
            const auto localX = std::ceil(x - rect.x);
            const auto localY = std::ceil(y - rect.y);
            const auto inside = rect.contains(x, y);
            switch (event.type) {
            case Type::mouseMoved:
                if (inside) {
                    hovered.push_back(window);
                    consumed = window->_eventMouseMove(uiState->buttons, localX, localY);
                }
                break;
            case Type::mouseButtonPressed:
                if (inside) {
                    if (window == modal && beginModifiedDrag(window)) {
                        return true;
                    }
                    consumed = window->_eventMouseDown(event.mouse.button, localX, localY);
                } else {
                    window->clearFocusedWidget();
                }
                break;
            case Type::mouseButtonReleased:
                consumed = window->_eventMouseUp(event.mouse.button, localX, localY);
                break;
            case Type::mouseScrolled:
                if (inside && event.mouse.scrollY != 0) {
                    consumed = event.mouse.scrollY > 0 ? window->_eventMouseDown(MouseButton::wheel, localX, localY)
                                                       : window->_eventMouseUp(MouseButton::wheel, localX, localY);
                }
                break;
            default:
                break;
            }
        }
        if (event.type == Type::mouseMoved) {
            for (const auto &window : uiState->mouseMoveWindows) {
                if (std::ranges::find(hovered, window) == hovered.end()) {
                    window->clearMouseHover();
                }
            }
            uiState->mouseMoveWindows.swap(hovered);
        }
        return consumed || modalVisible;
    }

    void NativeWindow::setUiFocusedWindow(const std::shared_ptr<ui::Window> &window) {
        if (uiState->focusedWindow != window) {
            if (uiState->focusedWindow) {
                uiState->focusedWindow->_eventLostFocus();
            }
            uiState->focusedWindow = window;
            if (uiState->focusedWindow) {
                uiState->focusedWindow->_eventGotFocus();
                if (uiState->stackWindows) {
                    ctx().events.push(UI_WINDOW_FOCUSED, std::weak_ptr<ui::Window>{uiState->focusedWindow});
                }
            }
        }
    }
}
