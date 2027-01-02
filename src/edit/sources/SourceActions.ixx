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

export module etabli.edit.sources.actions;

import std;
import etabli.types;

export namespace etabli::edit {
    struct SourceAction {
        std::string icon;
        std::string labelKey;
        std::vector<std::string_view> extensions;
        void (*run)(
            unique_id windowId,
            const std::filesystem::path &path);
        std::string_view language{};
    };

    std::span<const SourceAction> getSourceActions();
    void openSourceBrowserLink(
        unique_id windowId,
        std::string_view url);
}
