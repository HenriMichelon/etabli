export module etabli.ui.icon_image;

import std;
import etabli.resources.image;
import etabli.ui.core;
import etabli.ui.icon;

export namespace etabli::ui {

    /**
     * %An Icon displaying a 2D image fitted into the widget rectangle.
     */
    class IconImage : public Icon {
    public:
        IconImage();

        /**
         * Constructs an icon displaying an already loaded image.
         */
        IconImage(const etabli::Image &image);

        /**
         * Constructs an icon displaying the image loaded from the given URI.
         */
        IconImage(const std::string &uri);

        /**
         * Displays an already loaded image.
         */
        void setImage(const etabli::Image &image);

        /**
         * Loads and displays an image.
         */
        void setImage(const std::string &uri);

        /**
         * Returns the displayed image or nullptr when the icon is empty.
         */
        auto getImage() const { return image; }

        float getSourceRatio() const override;

    private:
        const etabli::Image *image{nullptr};
    };
}
