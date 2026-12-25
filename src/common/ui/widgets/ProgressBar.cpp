module etabli.ui.progress_bar;

import etabli.ui.alignment;

namespace etabli::ui {

    ProgressBar::ProgressBar(
        const Orientation orientation,
        const float min,
        const float max,
        const float value,
        const float step)
        : ValueSelect{
              PROGRESSBAR,
              min,
              max,
              value,
              step},
          orientation{orientation} {
        drawBackground = false;
    }

    void ProgressBar::setResources(const std::string &resBox) {
        if (box != nullptr) {
            return;
        }
        box = create<Box>(resBox, Alignment::FILL);
    }

    void ProgressBar::setDisplay(const Display display) {
        this->display = display;
        refresh();
    }

    void ProgressBar::setOrientation(const Orientation orientation) {
        this->orientation = orientation;
        refresh();
    }

}