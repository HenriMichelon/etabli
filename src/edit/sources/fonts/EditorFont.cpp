/*
 * GNU LGPL v3 with AI Restrictions
 * Copyright (c) 2026-present, Henri Michelon
 *
 * This software is licensed under the GNU Lesser General Public
 * License version 3 (LGPL v3), with additional restrictions
 * prohibiting its use for training or improving artificial
 * intelligence and machine learning systems.
 *
 * Commercial use, modification, and redistribution are permitted,
 * subject to the terms and conditions of the license.
 *
 * This software is provided "AS IS", without warranty of any kind.
 *
 * See the LICENSE file at the root of this repository for
 * the complete license terms and conditions.
 */

module etabli.edit.sources.editor_font;

import std;
import etabli.edit.preferences;
import etabli.edit.ui.theme;
import etabli.resources.font;
import etabli.ui.monospace_font;

namespace etabli::edit {
    namespace {
        struct EditorSdfSettings {
            std::optional<float> threshold;
            float edgeWidth{1.0f};

            bool operator==(const EditorSdfSettings &) const = default;
        };

        EditorSdfSettings editorSdfSettings() {
            const auto theme = Theme::load();
            return {theme.MONOSPACE_SDF_THRESHOLD, theme.SDF_EDGE_WIDTH};
        }
    }

    float getSourceEditorFontScale() {
        return static_cast<float>(Preferences{}.getFontScale("sourceEditor", Theme::load().SOURCE_FONT_SCALE));
    }

    std::shared_ptr<Font> loadEditorFont() {
        static std::weak_ptr<Font> cached;
        static EditorSdfSettings cachedSettings;
        const auto settings = editorSdfSettings();
        if (const auto font = cached.lock(); font && cachedSettings == settings) {
            return font;
        }
        const auto font = ui::createMonospaceFont();
        if (settings.threshold) {
            font->setOutlineThreshold(*settings.threshold);
        }
        font->setSdfEdgeWidth(settings.edgeWidth);
        cachedSettings = settings;
        cached = font;
        return font;
    }
}
