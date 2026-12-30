module;

#include <stdio.h>

export module etabli.compositor;

extern "C" int etabli_run_wlroots(const char *displayFile);

export namespace etabli {
    int runCompositor(
        int argc,
        char **argv) {
        if (argc != 2) {
            fputs("Usage: etabli-compositor <display file>\n", stderr);
            return 2;
        }
        return etabli_run_wlroots(argv[1]);
    }
}
