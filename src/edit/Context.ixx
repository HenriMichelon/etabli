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

export module etabli.edit.context;

import std;
import etabli.edit.keymap;
import etabli.edit.sources.lsp_servers;
import etabli.native_window;
import etabli.ui.tooltip;

export namespace etabli::edit {
    struct Context {
        NativeWindow &window;
        ui::TooltipManager tooltipManager;
        KeymapManager keymap;
        LanguageServers languageServers;

        Context(NativeWindow &window,
                std::function<void()> requestQuit)
            : window{window},
              tooltipManager{window},
              keymap{window,
                     std::move(requestQuit)} {}
    };
}
