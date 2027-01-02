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

export module etabli.app.file_chooser_portal;

import std;
import etabli.app.theme;
import etabli.native_window;
import etabli.ui.core;

export namespace etabli {

    class FileChooserPortal {
    public:
        FileChooserPortal(
            const NativeWindowConfiguration &configuration,
            const theme::Theme &appearance,
            const ui::Window &desktop);
        ~FileChooserPortal();

        void process();
        void appendWindows(std::vector<NativeWindow *> &windows);

    private:
        struct Impl;
        std::unique_ptr<Impl> impl;
    };

}
