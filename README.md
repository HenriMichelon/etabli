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
- On Linux, install LLVM 22 with Clang, `clang-scan-deps`, libc++ (including its C++ module sources), and libc++abi. Install Ninja, pkg-config, and the development packages for PNG, JPEG, XCB, xkbcommon, and Wayland. The default Wayland build also requires `wayland-scanner` and `wayland-protocols`.
- On Windows, install [Visual Studio 2022](https://visualstudio.microsoft.com/) with the **Desktop development with C++** workload, including MSVC and the Windows SDK.

CMake downloads additional dependencies during configuration.

### Linux with LLVM 22

```bash
git clone --recurse-submodules https://codeberg.org/HenriMichelon/etabli.git
cd etabli
cmake -S . -B build-debug -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_C_COMPILER=clang-22 -DCMAKE_CXX_COMPILER=clang++-22
cmake --build build-debug --parallel 4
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
