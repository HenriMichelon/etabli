module etabli.ui.icon;

import std;
namespace etabli::ui {

    Icon::Icon(const Type type) : Widget{type} {}

    void Icon::setColor(const Color &color) {
        this->color = color;
        customColor = true;
        refresh();
    }

    void Icon::resetColor() {
        if (!customColor) {
            return;
        }
        customColor = false;
        refresh();
    }

    void Icon::setScale(const float scale) {
        const auto clamped = std::clamp(scale, 0.0f, 1.0f);
        if (clamped == this->scale) {
            return;
        }
        this->scale = clamped;
        refresh();
    }

    Rect Icon::getDrawingRect(const float screenRatio) const {
        const auto sourceRatio = getSourceRatio();
        const auto &rect = getRect();
        if ((sourceRatio <= 0.0f) || (screenRatio <= 0.0f) || (rect.width <= 0.0f) || (rect.height <= 0.0f)) {
            return {};
        }
        const auto availableWidth = rect.width * screenRatio * scale;
        const auto availableHeight = rect.height * scale;
        const auto height = std::min(availableHeight, availableWidth / sourceRatio);
        const auto width = height * sourceRatio / screenRatio;
        return {rect.x + (rect.width - width) / 2.0f, rect.y + (rect.height - height) / 2.0f, width, height};
    }

}
