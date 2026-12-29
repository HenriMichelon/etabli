export module etabli.edit.sources.editor_font;

import std;
import etabli.resources.font;

namespace etabli::edit {
    export std::shared_ptr<Font> loadEditorFont();
    export float getSourceEditorFontScale();
}
