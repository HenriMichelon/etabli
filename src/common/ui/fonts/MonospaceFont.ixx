export module etabli.ui.monospace_font;

import std;
import etabli.resources.font;

namespace etabli::ui {
    std::vector<char> monospaceFontFace();
    std::string monospaceFontMetadata();
    std::vector<char> monospaceFontAtlas();

    export std::shared_ptr<Font> createMonospaceFont();
}
