# Établi

Établi brings the familiar workflow and style of 1990s desktops to Linux and Windows. 
Open files from desktop icons, launch programs from the applications menu, and switch between windows from the desktop bar. 
It also includes Edit, an IDE built with the same framework.

This project is built on a custom C++ 23 framework derived from [Lysa Engine](https://codeberg.org/LysaEngine/lysa_engine) and an UI toolkit derived from [Lysa UI](https://codeberg.org/LysaEngine/lysa_ui)
which roots dating backs to the original 1996 [UI add-on of the nmo-sdk project](https://github.com/HenriMichelon/nmo-sdk).

The UI uses GPU-accelerated 2D vector rendering with analytic signed distance fields (SDFs) for geometric primitives and a multi-channel signed distance field (MSDF) atlas for text. It runs on Vulkan or DirectX 12 through [Vireo RHI](https://codeberg.org/LysaEngine/vireo_rhi).

## Établi

![etabli](docs/images/etabli-1.png)

- **Application launcher** for browsing and opening installed applications.
- **Desktop bar** with access to applications, the clock, and session controls. Choose its position and date and time formats, and right-click bar items to open their context menus.
- **Built-in tools** include a calendar, a log viewer, a screenshot tool, and a session lock.
- **File management** for browsing folders, organizing files, and restoring items from the trash. Drag a selection box to select multiple items in folder windows, and browse with cached image thumbnails and icons for different file and folder types.
- **Default applications** settings for choosing which apps Établi uses to open files and links.
- **Desktop shortcuts** for quick access to files, folders, and websites. Drop a web link onto the desktop to create a shortcut, or use the launcher editor to configure `.desktop` launchers.
- **Desktop customization** with themes and settings for the desktop and its bar.
- **Wayland desktop session** on Linux with the Établi compositor.

### Default keyboard shortcuts

| Context | Shortcuts |
| --- | --- |
| Desktop | `Super+Tab` Show desktop, `Print Screen` or `Super+Shift+S` Take screenshot |
| Integrated windows | `Alt+F4` Close the active window or open the logout dialog on an empty desktop |
| Terminal | `Ctrl+Shift+T` Open a terminal tab, `Ctrl+Shift+C` / `Ctrl+Shift+V` Copy / paste, `Ctrl+Page Up` / `Ctrl+Page Down` Switch terminal tabs, `Shift+Page Up` / `Shift+Page Down` Scroll, `Ctrl+Enter` Restart a stopped session, `Ctrl` + mouse wheel Change terminal font size |
| Windows shell and Wayland sessions | `Super+L` Lock the session, `Alt+Tab` Cycle forwards, `Alt+Shift+Tab` Cycle backwards, `Alt+F4` Close, `Alt+F9` Minimize, `Alt+F10` Toggle maximize, `Alt+F11` Toggle fullscreen, `Alt` + left-button drag Move a window, `Alt` + right-button drag Resize a window from the corner nearest the starting point , `Ctrl+Alt+←` / `Ctrl+Alt+→` Snap or restore window |
| Applications | `Enter` Launch selected app |
| File browsing | `F5` Refresh, `Ctrl+H` Toggle hidden files, `Alt+←` or `Backspace` Back, `Alt+→` Forward, `Alt+↑` Parent folder,  `Ctrl` + mouse wheel Zoom in or out  |
| View navigation | `Tab` / `Shift+Tab` or arrow keys Move between items |
| File actions | `Enter` Open, `Super+Click` Open in current window, `Ctrl+C` Copy, `Ctrl+X` Cut, `Ctrl+V` Paste, `Insert` New folder, `F2` Rename, `Delete` Move to trash, `Ctrl` + mouse wheel Zoom in or out |
| Controls and inputs | `Enter` Activate focused control or confirm a name or location, `Esc` Cancel name entry or clear the name filter |

`Super` is the Windows key on most keyboards.

Window cycling switches focus immediately and includes the Etabli integrated windows. 

For convenience under Windows the Windows key alone still open the original Windows start menu.

## Edit

![edit](docs/images/edit-1.png)

- **Code editing and navigation** with syntax highlighting, a project file tree, and search across files, text, and symbols using LSP.
- **Project detection** for CMake, Go, Flutter, and Docker Compose.
- **Integrated builds and debugging** for CMake, Flutter and Go projects, with GDB or LLDB for CMake and Delve for Go and Flutter.
- **Git integration** for reviewing changes and managing them from the IDE.
- **Integrated terminal** for running shell commands alongside the editor.
- **HTTP client** for sending requests and reviewing responses.

### Default keyboard shortcuts

| Context | Shortcuts |
| --- | --- |
| Workspace | `Ctrl+S` Save file, `Ctrl+W` Close editor tab, `Ctrl+Page Up` / `Ctrl+Page Down` Switch tabs, `Shift+Esc` Toggle bottom panel, `Ctrl+Q` Quit |
| Editing | `Ctrl+A` Select all, `Ctrl+C` / `Ctrl+X` / `Ctrl+V` Copy / cut / paste, `Ctrl+Z` Undo, `Ctrl+Y` or `Ctrl+Shift+Z` Redo |
| Lines | `Ctrl+D` / `Ctrl+Shift+D` Duplicate down / up, `Alt+↑` / `Alt+↓` Move up / down, `Ctrl+Enter` Insert line above, `Ctrl+/` or `Ctrl+Shift+/` Toggle comment, `Tab` / `Shift+Tab` Indent / outdent |
| Cursor and selection | Arrows, `Home` / `End`, `Page Up` / `Page Down` Move cursor, add `Shift` to select, `Ctrl+←` / `Ctrl+→` Move by word, `Ctrl+Home` / `Ctrl+End` Jump to file start / end, `Ctrl+↑` / `Ctrl+↓` Scroll |
| Text input | `Enter` or `Shift+Enter` Insert newline, `Backspace` / `Delete` Delete before / after cursor, add `Ctrl` to delete by word |
| Find and replace | `Ctrl+F` Find in file, `Ctrl+H` Replace in file, `Enter` / `Shift+Enter` Next / previous match, `Enter` in the replacement field Replace, `Esc` Close search |
| Project search | `Ctrl+P` Search symbols, `Ctrl+Shift+P` Search files, `Ctrl+Alt+P` Search text, `Tab` Cycle search tabs, `↑` / `↓` or `Page Up` / `Page Down` Browse results, `Enter` Open result, `Esc` Close search |
| Code tools | `Ctrl+Space` Complete, `Ctrl+Shift+Space` Show signature, `F12` Go to definition, `Shift+F12` Find references, `F2` Rename symbol, `Alt+Shift+F` Format, `Ctrl+Shift+O` Document symbols, `Ctrl+T` Workspace symbols, `Esc` Dismiss suggestions |
| Project and debugger | `F5` Run, `F6` Debug, `F7` Build, `F9` Toggle breakpoint at cursor |
| Terminal | `Ctrl+Shift+C` / `Ctrl+Shift+V` Copy / paste, `Ctrl+Page Up` / `Ctrl+Page Down` Switch terminal tabs, `Shift+Page Up` / `Shift+Page Down` Scroll, `Ctrl+Enter` Restart a stopped session |
| Logs | `Ctrl+C` Copy selection |

## Building, running and installing

### Prerequisites

- Git and [CMake 3.29 or later](https://cmake.org/download/).
- [Vulkan SDK 1.4 or later](https://vulkan.lunarg.com/). On Linux, source `setup-env.sh` from the SDK installation before configuring CMake.
- On Windows, install [Visual Studio 2022](https://visualstudio.microsoft.com/) with the **Desktop development with C++** workload, 
including MSVC and the Windows SDK and install [CMake](https://cmake.org/)

CMake downloads additional dependencies during configuration.

### Linux with LLVM 22

#### Build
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

#### Install

To install Établi as a desktop session, build and install the release configuration :

```bash
cmake -S . -B build-release -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang-22 -DCMAKE_CXX_COMPILER=clang++-22
cmake --build build-release --parallel 8
sudo cmake --install build-release --config Release
```

### Windows with MSVC

#### Build

Run these commands from the **x64 Native Tools Command Prompt for VS 2022**.

```bat
git clone --recurse-submodules https://codeberg.org/HenriMichelon/etabli.git
cd etabli
cmake -S . -B build-debug -G "Visual Studio 17 2022"
cmake --build build-debug --config Debug --parallel 4
.\build-debug\Debug\bin\etabli.exe
```

#### Install

Install Établi as your Windows desktop shell :

Open PowerShell in the repository root under the Windows account that will use Établi. 
Run the following to launch the setup script with administrator privileges. 
Approve the UAC prompt using the same account, since the script configures the Windows account that runs it.

```powershell
cmake -S . -B build-release -G "Visual Studio 17 2022"
cmake --build build-release --config Release --parallel 4
$script = (Resolve-Path '.\src\etabli\scripts\Set-EtabliShell.ps1').Path
$etabli = (Resolve-Path '.\build-release\Release\bin\etabli.exe').Path
Start-Process powershell.exe -Verb RunAs -Wait -ArgumentList "-NoProfile -File `"$script`" -Shell Etabli -EtabliPath `"$etabli`""
```

Log out and Log back in to start the Établi desktop session.

To restore Explorer :

```powershell
$script = (Resolve-Path '.\src\etabli\scripts\Set-EtabliShell.ps1').Path
Start-Process powershell.exe -Verb RunAs -Wait -ArgumentList "-NoProfile -File `"$script`" -Shell Explorer"
```
