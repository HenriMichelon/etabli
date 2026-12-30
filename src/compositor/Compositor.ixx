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
