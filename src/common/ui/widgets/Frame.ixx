export module etabli.ui.frame;

import etabli.context;
import etabli.geometry_2d;
import etabli.ui.panel;

export namespace etabli::ui {

    /**
     * A rectangular frame widget with an optional title.
     */
    class Frame : public Panel {
    public:
        Frame(const std::string &title);

        /**
         * Returns the current title of the widget.
         */
        auto &getTitle() const { return title; }

        /**
         * Changes the title of the widget.
         */
        void setTitle(const std::string &title);

        /**
         * Sets the title text color.
         */
        void setTitleColor(const Color &color) { textColor = color; }

        /**
         * Returns the title text color.
         */
        auto getTitleColor() const { return textColor; }

    protected:
        void eventAttach() override;

    private:
        std::string title{};
        Color textColor{0, 0, 0, 0};
    };

}
