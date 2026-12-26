module etabli.edit.sources.editor_font;

namespace etabli::edit {
    std::shared_ptr<Font> loadEditorFont() {
        static std::weak_ptr<Font> cached;
        if (const auto font = cached.lock()) {
            return font;
        }
        const auto font = std::make_shared<Font>(
            editorFontFace(),
            editorFontMetadata(),
            editorFontAtlas(),
            "JetBrainsMono-ExtraLight");
        font->setRoundedInterior(0.85f);
        font->setRoundedOutline(0.45f);
        cached = font;
        return font;
    }
}
