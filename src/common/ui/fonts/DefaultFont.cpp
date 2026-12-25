module etabli.ui.default_font;

namespace etabli::ui {

    std::shared_ptr<Font> createDefaultFont() {
        return std::make_shared<Font>(
            _defaultFontFace(),
            _defaultFontMetadata(),
            _defaultFontAtlas(),
            DEFAULT_FONT_NAME);
    }

}
