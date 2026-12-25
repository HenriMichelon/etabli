export module etabli.ui.default_font;

import std;
import etabli.resources.font;

namespace etabli::ui {

    std::vector<char> _defaultFontFace();
    std::string _defaultFontMetadata();
    std::vector<char> _defaultFontAtlas();

    export constexpr auto DEFAULT_FONT_NAME{"Inter_24pt-Regular"};

    /**
     * Creates the default font of the UI from memory
     */
    export std::shared_ptr<Font> createDefaultFont();

}
