module etabli.ui.icon_image;

import etabli.context;

namespace etabli::ui {

    IconImage::IconImage() : Icon{ICONIMAGE} {}

    IconImage::IconImage(const etabli::Image &image) : Icon{ICONIMAGE} { setImage(image); }

    IconImage::IconImage(const std::string &uri) : Icon{ICONIMAGE} { setImage(uri); }

    void IconImage::setImage(const etabli::Image &image) {
        if (this->image == &image) {
            return;
        }
        this->image = &image;
        refresh();
    }

    void IconImage::setImage(const std::string &uri) { setImage(ctx().images.load(uri)); }

    float IconImage::getSourceRatio() const {
        if ((image == nullptr) || (image->getHeight() == 0)) {
            return 0.0f;
        }
        return static_cast<float>(image->getWidth()) / static_cast<float>(image->getHeight());
    }

}
