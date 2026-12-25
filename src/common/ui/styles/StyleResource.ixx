export module etabli.ui.style_resource;

import std;
import etabli.geometry_2d;
import etabli.types;

import etabli.ui.uiresource;

export namespace etabli::ui {

    /**
     * UI resources shared by all the built-in vector styles.
     */
    class StyleResource : public UIResource {
    public:
        /**
         * Style appearance options.
         */
        enum Style {
            FLAT,   //! Flat appearance
            RAISED, //! Raised (3D border, elevated container) appearance
            LOWERED //! Lowered (3D border, outlined container) appearance
        };

        Style style{RAISED};     //! Current style appearance
        float width{0};          //! Requested width
        float height{0};         //! Requested height
        bool customColor{false}; //! Whether a custom color is used
        Color color{0.0f};       //! Custom color value

        /**
         * Constructor.
         * @param resource Resource description string made of `;`-separated
         *        "key=value" pairs, in any order. Supported keys:
         *        - width=<float>
         *        - height=<float>
         *        - style=FLAT|RAISED|LOWERED
         *        - color=<r>,<g>,<b>,<a> (comma-separated floats)
         *        Example: "style=RAISED;width=100;color=1,0,0,1".
         */
        StyleResource(const std::string &resource);

    private:
        void splitResString(const std::string &resource);
    };
}
