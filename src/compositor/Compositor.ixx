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

module;

#include <stdio.h>
#include <string.h>

export module etabli.compositor;

import etabli.locale;

extern "C" int etabli_run_wlroots(
    const char *displayFile,
    const char *sessionLauncher);

export namespace etabli {
    int runCompositor(
        int argc,
        char **argv) {
        if (argc == 3 && strcmp(argv[1], "--session") == 0) {
            Locale::load("etabli");
            return etabli_run_wlroots(nullptr, argv[2]);
        }
        if (argc == 2 && strcmp(argv[1], "--session") != 0) {
            Locale::load("etabli");
            return etabli_run_wlroots(argv[1], nullptr);
        }
        fputs("Usage: etabli-compositor <display file> | --session <session launcher>\n", stderr);
        return 2;
    }
}
