module etabli.edit.sources.editor_font;

import std;
import etabli.edit.preferences;
import etabli.edit.ui.theme;
import etabli.resources.font;

namespace etabli::edit {
    namespace {
        struct EditorSdfSettings {
            std::optional<float> threshold;
            float edgeWidth{1.0f};

            bool operator==(const EditorSdfSettings &) const = default;
        };

        EditorSdfSettings editorSdfSettings() {
            if (Preferences{}.getEditorTheme() != "windows95") {
                return {};
            }
            static const auto settings = [] {
                const auto theme = Theme::load();
                return EditorSdfSettings{theme.MONOSPACE_SDF_THRESHOLD, theme.SDF_EDGE_WIDTH};
            }();
            return settings;
        }
    }

    float getSourceEditorFontScale() {
        return static_cast<float>(Preferences{}.getFontScale("sourceEditor", Theme::SOURCE_EDITOR_FONT_SCALE));
    }

    std::shared_ptr<Font> loadEditorFont() {
        static std::weak_ptr<Font> cached;
        static EditorSdfSettings cachedSettings;
        const auto settings = editorSdfSettings();
        if (const auto font = cached.lock(); font && cachedSettings == settings) {
            return font;
        }
        const auto font = std::make_shared<Font>(
            editorFontFace(),
            editorFontMetadata(),
            editorFontAtlas(),
            "JetBrainsMono-ExtraLight");
        font->setRoundedInterior(0.85f);
        font->setRoundedOutline(0.45f);
        if (settings.threshold) {
            font->setOutlineThreshold(*settings.threshold);
        }
        font->setSdfEdgeWidth(settings.edgeWidth);
        cachedSettings = settings;
        cached = font;
        return font;
    }
}
