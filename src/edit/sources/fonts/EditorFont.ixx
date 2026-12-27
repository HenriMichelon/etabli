export module etabli.edit.sources.editor_font;

import std;
import etabli.resources.font;

namespace etabli::edit {
    std::vector<char> editorFontFace();
    std::string editorFontMetadata();
    std::vector<char> editorFontAtlas();

    export std::shared_ptr<Font> loadEditorFont();
    export float getSourceEditorFontScale();
}
