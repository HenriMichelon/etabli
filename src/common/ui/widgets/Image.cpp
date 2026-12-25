module etabli.ui.image;

import etabli.ui.core;

namespace etabli::ui {

    Image::Image(
        const etabli::Image &image,
        const bool autoSize,
        const bool fixedSize)
        : Widget{IMAGE},
          autoSize{autoSize},
          fixedSize{autoSize ? false : fixedSize} {
        consumeMouseEvent = true;
        setImage(image);
    }

    Image::Image(
        const bool autoSize,
        const bool fixedSize)
        : Widget{IMAGE},
          autoSize{autoSize},
          fixedSize{autoSize ? false : fixedSize} {
        consumeMouseEvent = true;
    }

    void Image::setSize(
        const float width,
        const float height) {
        if (autoSize) {
            return;
        }
        if (!isAttached()) {
            pendingSize = true;
            pendingWidth = width;
            pendingHeight = height;
            return;
        }
        if ((fixedSize || (width == 0 && height == 0)) && rect.width == 0 && rect.height == 0) {
            const auto ratio = getRenderer().getAspectRatio();
            Widget::setSize(std::round(width / ratio), height);
        } else if (!fixedSize) {
            Widget::setSize(width, height);
        }
    }

    void Image::autoResize() {
        const auto ratio = getRenderer().getAspectRatio();
        Widget::setSize(std::round(image->getWidth() / ratio), static_cast<float>(image->getHeight()));
    }

    void Image::eventAttach() {
        if (image && autoSize) {
            autoResize();
        } else if (pendingSize) {
            pendingSize = false;
            setSize(pendingWidth, pendingHeight);
        }
        Widget::eventAttach();
    }

    void Image::setColor(const Color &color) {
        this->color = color;
        refresh();
    }

    void Image::setAutoSize(const bool autoSize) {
        if (autoSize == this->autoSize) {
            return;
        }
        this->autoSize = autoSize;
        if (autoSize && image && isAttached()) {
            this->autoResize();
        }
    }

    void Image::setKeepAspectRatio(const bool keepAspectRatio) {
        if (keepAspectRatio == this->keepAspectRatio) {
            return;
        }
        this->keepAspectRatio = keepAspectRatio;
        refresh();
    }

    Rect Image::getDrawingRect() const {
        const auto screenRatio = getWindow().getAspectRatio();
        if (!keepAspectRatio || (image == nullptr) || (screenRatio <= 0.0f) || (rect.width <= 0.0f) ||
            (rect.height <= 0.0f)) {
            return rect;
        }
        const auto sourceRatio = static_cast<float>(image->getWidth()) / static_cast<float>(image->getHeight());
        if (sourceRatio <= 0.0f) {
            return rect;
        }
        const auto height = std::min(rect.height, rect.width * screenRatio / sourceRatio);
        const auto width = height * sourceRatio / screenRatio;
        return {rect.x + (rect.width - width) / 2.0f, rect.y + (rect.height - height) / 2.0f, width, height};
    }

    void Image::setImage(const std::string &uri) { setImage(ctx().images.load(uri)); }

    void Image::setImage(const etabli::Image &image) {
        if (this->image == &image) {
            return;
        }
        this->image = &image;
        if (this->image) {
            if (autoSize) {
                if (isAttached()) {
                    autoResize();
                }
            } else if (!fixedSize) {
                refresh();
            }
        }
    }

}
