# Établi

Établi brings the familiar workflow and style of 1990s desktops to Linux and Windows. 
Open files from desktop icons, launch programs from the applications menu, and switch between windows from the desktop bar. 
It also includes Edit, an IDE built with the same framework.

This project is built on a custom C++ 23 framework derived from [Lysa Engine](https://codeberg.org/LysaEngine/lysa_engine) and an UI toolkit derived from [Lysa UI](https://codeberg.org/LysaEngine/lysa_ui)
which roots dating backs to the original 1996 [UI add-on of the nmo-sdk project](https://github.com/HenriMichelon/nmo-sdk).

The UI's 2D vector rendering is implemented with Vulkan or DirectX 12 through [Vireo RHI](https://codeberg.org/LysaEngine/vireo_rhi).

## Établi

![etablie](docs/images/etabli-1.png)

- **Application launcher** for browsing and opening installed applications.
- **Desktop bar** with access to applications, the clock, and session controls.
- **File management** for browsing folders, organizing files, and restoring items from the trash.
- **Desktop customization** with themes and settings for the desktop and its bar.
- **Wayland desktop session** on Linux with the Établi compositor.

## Edit

![edit](docs/images/edit-1.png)

- **Code editing and navigation** with syntax highlighting, a project file tree, and search across files, text, and symbols using LSP.
- **Project detection** for CMake, Go, Flutter, and Docker Compose.
- **Integrated builds and debugging** for CMake, Flutter and Go projects, with GDB or LLDB for CMake and Delve for Go and Flutter.
- **Git integration** for reviewing changes and managing them from the IDE.
- **Integrated terminal** for running shell commands alongside the editor.
- **HTTP client** for sending requests and reviewing responses.

## Building and running

### Prerequisites

- Git and [CMake 3.29 or later](https://cmake.org/download/).
- [Vulkan SDK 1.4 or later](https://vulkan.lunarg.com/). On Linux, source `setup-env.sh` from the SDK installation before configuring CMake.
- On Windows, install [Visual Studio 2022](https://visualstudio.microsoft.com/) with the **Desktop development with C++** workload, 
including MSVC and the Windows SDK and install [CMake](https://cmake.org/)

CMake downloads additional dependencies during configuration.

### Linux with LLVM 22

On Debian-based distributions that provide wlroots 0.18 install these packages to build Établi with its Wayland compositor :

```bash
sudo apt update
sudo apt install git cmake ninja-build pkg-config binutils \
    clang-22 clang-tools-22 libc++-22-dev libc++abi-22-dev \
    libc6-dev libpng-dev libjpeg-dev libglib2.0-dev \
    libx11-dev libxcb1-dev libxkbcommon-dev \
    libwayland-dev libwayland-bin wayland-protocols libpolkit-agent-1-dev \
    libwlroots-0.18-dev libinput-dev libudev-dev libpixman-1-dev \
    libpango1.0-dev librsvg2-dev libjson-c-dev libdrm-dev
```

The build still uses X11 and XCB libraries for screen capture and window tracking. 
If your wlroots package was built with XWayland support, also install `libxcb-icccm4-dev` and `libxcb-ewmh-dev`.

Run the development build in a nested Établi compositor from an existing Wayland session :

```bash
git clone --recurse-submodules https://codeberg.org/HenriMichelon/etabli.git
cd etabli
cmake -S . -B build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang-22 -DCMAKE_CXX_COMPILER=clang++-22
cmake --build build-debug --parallel 8 --target etabli-nested
```

To install Établi as a desktop session, build and install the release configuration.

```bash
cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang-22 -DCMAKE_CXX_COMPILER=clang++-22
cmake --build build-release --parallel 8
sudo cmake --install build-release --config Release
```

### Windows with MSVC

Run these commands from the **x64 Native Tools Command Prompt for VS 2022**.

```bat
git clone --recurse-submodules https://codeberg.org/HenriMichelon/etabli.git
cd etabli
cmake -S . -B build-debug -G "Visual Studio 17 2022" -A x64
cmake --build build-debug --config Debug --parallel 4
.\build-debug\Debug\bin\etabli.exe
```
