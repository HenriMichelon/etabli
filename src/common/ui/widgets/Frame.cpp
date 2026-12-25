module etabli.ui.frame;

import etabli.ui.core;

namespace etabli::ui {

    Frame::Frame(const std::string &title)
        : Panel{FRAME},
          title{title} {}

    void Frame::eventAttach() {
        if ((textColor == Color{0, 0, 0, 0})) {
            textColor = getStyle().getTextColor();
        }
        Panel::eventAttach();
    }

    void Frame::setTitle(const std::string &title) {
        this->title = title;
        resizeChildren();
        refresh();
    }

}
