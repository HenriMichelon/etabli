#include <windows.h>

extern int etabliMain();

int WINAPI WinMain(
    HINSTANCE,
    HINSTANCE,
    LPSTR,
    int) {
    return etabliMain();
}
