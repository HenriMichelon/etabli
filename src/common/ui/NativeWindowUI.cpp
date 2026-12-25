module etabli.ui.core;

import std;
import etabli.context;
import etabli.resources.font;
import etabli.ui.default_font;
import etabli.ui.event;

namespace etabli {
    struct NativeWindow::UiState {
        Vector2DRenderer renderer;
        std::shared_ptr<Font> defaultFont;
        std::shared_ptr<ui::Style> defaultStyle;
        std::recursive_mutex windowsMutex;
        std::list<std::shared_ptr<ui::Window>> windows;
        std::list<std::shared_ptr<ui::Window>> mouseMoveWindows;
        std::set<std::shared_ptr<ui::Window>> removedWindows;
        std::shared_ptr<ui::Window> focusedWindow;
        std::shared_ptr<ui::Window> modalWindow;
        float defaultFontScale = 0.7f;
        std::uint32_t buttons = 0;

        UiState(
            const vireo::Vireo &device,
            vireo::ImageFormat format)
            : renderer{
                  device,
                  format},
              defaultFont{ui::createDefaultFont()},
              defaultStyle{ui::Style::create()} {}
    };

    void NativeWindow::configureUi(
        const vireo::Vireo &device,
        vireo::ImageFormat format) {
        if (uiState || !isOpen() || closing) {
            throw std::logic_error("UI configuration requires an open native window without a UI");
        }
        ctx().images.setDevice(device);
        uiState = std::make_shared<UiState>(device, format);
        resizeUi({static_cast<std::uint32_t>(clientSize.width), static_cast<std::uint32_t>(clientSize.height)});
        handleUiEvent = [](NativeWindow &window, const NativeWindowEvent &event) {
            return window.processUiEvent(event);
        };
    }

    void NativeWindow::detachUi() {
        if (!uiState) {
            return;
        }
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
        uiState->renderer.resize(extent);
        for (const auto &window : uiState->windows) {
            window->_eventAspectRatioChanged();
        }
    }

    std::shared_ptr<ui::Window> NativeWindow::createUiWindow(const Rect &rect) {
        return addUiWindow(std::make_shared<ui::Window>(rect));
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
            uiState->removedWindows.erase(window);
            if (uiState->focusedWindow == window) {
                uiState->focusedWindow = nullptr;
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
        std::uint32_t highestLayer = ui::Window::MODAL_LAYER - 1;
        for (const auto &window : uiState->windows) {
            if (!window->isModal()) {
                highestLayer = std::max(highestLayer, window->draw(0));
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
        uiState->removedWindows.insert(window);
    }

    std::shared_ptr<ui::Window> NativeWindow::findUiWindow(const std::string &name) const {
        if (!uiState || name.empty()) return nullptr;
        for (const auto &window : uiState->windows) {
            if (window->getName() == name && !uiState->removedWindows.contains(window)) return window;
        }
        return nullptr;
    }

    bool NativeWindow::processUiEvent(const NativeWindowEvent &event) {
        using Type = NativeWindowEvent::Type;
        if (event.type == Type::resized) {
            if (event.width > 0 && event.height > 0) {
                resizeUi({static_cast<std::uint32_t>(event.width), static_cast<std::uint32_t>(event.height)});
            }
            return false;
        }
        if (event.type == Type::closeRequested) {
            return false;
        }

        auto lock = std::lock_guard(uiState->windowsMutex);
        const auto modal = uiState->modalWindow;
        const auto modalVisible = modal && modal->isVisible();
        if (event.type == Type::textInput) {
            const auto focused = uiState->focusedWindow;
            return (focused && focused->isVisible() && focused->_eventTextInput(event.text)) || modalVisible;
        }
        if (event.type == Type::keyPressed || event.type == Type::keyReleased) {
            const auto focused = uiState->focusedWindow;
            if (focused && focused->isVisible()) {
                return (event.type == Type::keyPressed ? focused->_eventKeyDown(event.key.code)
                                                       : focused->_eventKeyUp(event.key.code)) ||
                       modalVisible;
            }
            return modalVisible;
        }

        if (clientSize.width <= 0 || clientSize.height <= 0) {
            return modalVisible;
        }
        const auto x = static_cast<float>(event.mouse.x) * VECTOR_2D_SCREEN_SIZE / clientSize.width;
        const auto y = (1.0f - static_cast<float>(event.mouse.y) / clientSize.height) * VECTOR_2D_SCREEN_SIZE;
        const auto button = static_cast<std::uint32_t>(event.mouse.button);
        if (event.type == Type::mouseButtonPressed) {
            uiState->buttons |= button;
        } else if (event.type == Type::mouseButtonReleased) {
            uiState->buttons &= ~button;
        }

        if (event.type == Type::mouseMoved) {
            ctx().events.push(ui::UIEvent::OnMouseMove, {.buttonsState = uiState->buttons, .x = x, .y = y}, id);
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
                    consumed = event.mouse.scrollY < 0 ? window->_eventMouseDown(MouseButton::wheel, localX, localY)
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
            }
        }
    }
}
