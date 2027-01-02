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

export module etabli.edit.file_actions;

import std;
import etabli.edit.events;
import etabli.event_subscriptions;
import etabli.ui.core;

export namespace etabli::edit {
    class FileActions {
    public:
        FileActions(ui::Window &owner);
        void setProjectRoot(const std::filesystem::path &root);

    private:
        ui::Window &owner;
        EventSubscriptions subscriptions;
        std::filesystem::path projectRoot;

        void requestName(const FileActionRequest &request) const;
        void confirmRemoval(const std::vector<std::filesystem::path> &selection) const;
        void duplicateFile(const std::filesystem::path &path) const;
    };
}
