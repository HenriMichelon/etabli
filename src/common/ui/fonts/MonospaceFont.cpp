module etabli.ui.monospace_font;

import std;
import etabli.resources.font;

namespace etabli::ui {
    std::shared_ptr<Font> createMonospaceFont() {
        const auto font = std::make_shared<Font>(
            monospaceFontFace(),
            monospaceFontMetadata(),
            monospaceFontAtlas(),
            "JetBrainsMono-ExtraLight");
        font->setRoundedInterior(0.85f);
        font->setRoundedOutline(0.45f);
        return font;
    }
}
