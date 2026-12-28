#include <cstdlib>
#include <windows.h>

extern int etabliMain(
    int argc,
    char **argv);

int WINAPI WinMain(
    HINSTANCE,
    HINSTANCE,
    LPSTR,
    int) {
    return etabliMain(__argc, __argv);
}
