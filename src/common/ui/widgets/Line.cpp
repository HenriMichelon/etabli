module etabli.ui.line;

namespace etabli::ui {

    Line::Line(const LineStyle style)
        : Widget{LINE},
          style{style} {
        allowChildren = false;
    }

    void Line::setLineStyle(const LineStyle style) {
        if (this->style != style) {
            this->style = style;
            resizeChildren();
            refresh();
        }
    }

}
