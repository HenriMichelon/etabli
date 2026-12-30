# Etabli

## Features

Edit is an IDE for Linux and Windows.

- **Code editing and navigation** with syntax highlighting, a project file tree, and search across files, text, and symbols.
- **Project detection** for CMake, Go, Flutter, and Docker Compose.
- **Integrated builds and debugging** for CMake, Flutter and Go projects, with GDB or LLDB for CMake and Delve for Go and Flutter.
- **Git integration** for reviewing changes and managing them from the IDE.
- **Integrated terminal** for running shell commands alongside the editor.
- **HTTP client** for sending requests and reviewing responses.


## Building and running Edit

### Prerequisites

- Git and [CMake 3.29 or later](https://cmake.org/download/).
- [Vulkan SDK 1.4 or later](https://vulkan.lunarg.com/). On Linux, source `setup-env.sh` from the SDK installation before configuring CMake.
- On Windows, install [Visual Studio 2022](https://visualstudio.microsoft.com/) with the **Desktop development with C++** workload, including MSVC and the Windows SDK.

CMake downloads additional dependencies during configuration.

### Linux with LLVM 22

On Debian-based distributions, install the packages for the default build with X11 and Wayland enabled.

```bash
sudo apt update
sudo apt install git cmake ninja-build pkg-config binutils libc6-dev \
  libpng-dev libjpeg-dev libgtk-3-dev libglib2.0-dev \
  libx11-dev libxcb1-dev libxcb-render0-dev libxkbcommon-dev \
  libwayland-dev libwayland-bin wayland-protocols libpolkit-agent-1-dev \ 
sudo apt install clang-22 clang-tools-22 libc++-22-dev libc++abi-22-dev
```

Install the Vulkan SDK as described above and source its `setup-env.sh` before running CMake. The build uses the SDK's `slangc` to compile shaders.

For the optional Wayland compositor, install the following packages on distributions that provide [wlroots 0.18](https://packages.debian.org/trixie/libwlroots-0.18-dev).

```bash
sudo apt install libwlroots-0.18-dev libpango1.0-dev librsvg2-dev libjson-c-dev libdrm-dev libxcb-icccm4-dev 
``` 

For optional window tracking through libxfce4windowing, add `libxfce4windowing-0-dev` version 4.19.3 or later.

```bash
git clone --recurse-submodules https://codeberg.org/HenriMichelon/etabli.git
cd etabli
cmake -S . -B build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang-22 -DCMAKE_CXX_COMPILER=clang++-22
cmake --build build-debug --parallel 8
./build-debug/bin/edit
```

### Windows with MSVC

Run these commands from the **x64 Native Tools Command Prompt for VS 2022**.

```bat
git clone --recurse-submodules https://codeberg.org/HenriMichelon/etabli.git
cd etabli
cmake -S . -B build-debug -G "Visual Studio 17 2022" -A x64
cmake --build build-debug --config Debug --parallel 4
.\build-debug\Debug\bin\edit.exe
```
