## [Unreleased]

### Établi desktop

- Run Établi as a Wayland desktop session on Linux or as the desktop shell on Windows.
- Launch installed applications from a categorized menu that refreshes as applications change. Add favorites and use the desktop bar to switch between running applications.
- Place the desktop bar at the top or bottom, configure its items and session actions, choose date and time formats, and use item context menus for direct access to settings.
- Open the integrated calendar, log viewer, screenshot tool, and session lock from the application catalog. The desktop clock also opens a calendar popup. The screenshot tool remembers the last save folder.
- Show the desktop, switch between native and integrated windows, and move, resize, minimize, maximize, or snap windows and restore them to their previous size. Customize desktop shortcuts from settings.
- Restore Établi windows and their saved geometry and view settings across sessions. Directory views also remember column widths, scroll position, and folder sort order.

### Files and launchers

- Browse folders and mounted volumes from the desktop. Choose which volumes appear on the desktop and use favorites and navigation history to return to frequently visited locations.
- Switch between icon and detailed views, zoom with Ctrl and the mouse wheel, toggle hidden files, and browse with file type labels, file and folder icons, and cached image thumbnails.
- Select multiple entries in directory windows by dragging a selection rectangle. Copy, cut, paste, and move files with drag and drop, with a replacement prompt for paste conflicts.
- Create and rename folders and files, move items to the trash, and browse, sort, or restore trashed items.
- Choose an application for an individual file with Open With or set defaults by file type. Configure the web browser, mail reader, file manager, and terminal emulator from Default Applications.
- Create and remove desktop shortcuts for files, folders, and websites, including by dropping URLs onto the desktop. Edit `.desktop` launchers with the integrated launcher editor.

### Sessions and system settings

- Configure themes, language, cursor appearance, and desktop settings through integrated settings windows.
- Configure multiple displays in Wayland, confirm display changes before keeping them, and reposition windows when a display is disconnected.
- Configure keyboard layouts and input settings, idle locking, display power saving, and laptop lid behavior in the Linux desktop session.
- Use integrated file chooser dialogs through the XDG desktop portal and handle Linux authorization requests through the polkit agent.
- Install or restore the Windows desktop shell with the provided PowerShell script. Open Windows Settings and launch applications with administrator privileges where available.

### Edit IDE

- Work with ordinary folders and projects that contain CMake, Go, Flutter, or Docker Compose subprojects. Reopen recent projects and switch between detected subprojects.
- Browse and filter project files in the tree, move files by drag and drop, and detect changes to open files made outside the editor.
- Edit in tabs with syntax highlighting for source, configuration, markup, and data files, including C++, CMake, Dart, Go, JavaScript, Lua, PowerShell, Python, Slang, SQL, HTML, XML, SVG, Markdown, JSON, TOML, and YAML.
- Find and replace in a file or across a project, search for files and symbols, reuse recent searches, and navigate back or forward through source locations.
- Use Language Server Protocol features for completion, signature help, diagnostics, formatting, definitions, references, renaming, and document and workspace symbols.
- Preview Markdown and images, open diffs in editor tabs, and inspect earlier versions through local file history.
- Configure CMake generators, compilers, and environment variables and save launch profiles for build, run, and debug workflows. Debug CMake projects with GDB or LLDB and Go projects with Delve. Flutter has integrated build, run, and debug actions.
- Track changes in the Git panel and file tree, review diffs, and manage changes through file actions and the Git panel.
- Run commands in tabbed terminal sessions with scrollback and restart controls. Follow source links from log output.
- Send HTTP requests from the integrated client, inspect responses, reuse variables and request history, and run request sequences.
- Customize keybindings, themes, and font scales for the interface, editor, panels, and terminal. Resize docked panels and retain their layout in preferences.

### Shared framework

- Render 2D vector primitives with analytic signed distance fields (SDFs) and text with multi-channel signed distance field (MSDF) font atlases. Run the renderer through Vireo RHI on Vulkan or DirectX 12.
- Load fonts, SVG icons, raster images, and cursor artwork through shared resource modules. Decode images and generate thumbnails for use in views and previews.
- Compose interfaces with reusable layouts, floating windows with title and resize bars, forms, tabs, menus, popups, and tooltips. Use shared layouts and controls for scrolling and keyboard navigation.
- Display and select items in sortable tables, trees, lists, and icon grids. Reuse directory views, text and numeric inputs, color controls, calendars, and interactive display layouts.
- Present common dialogs for opening and saving files, choosing folders and colors, entering text, and confirming actions. Applications can supply their own preferences to the shared file chooser.
- Use a common native window interface across Linux and Windows for window lifecycle, keyboard and pointer events, clipboard text, and drag and drop. Share window management behavior for focus, movement, resizing, and snapping.
- Discover running applications, launch tools, run child processes with configurable environments, and watch directories for filesystem changes through platform-specific implementations.
- Coordinate application work through the shared main loop, event subscriptions, signals, deferred actions, timers, and asynchronous task pool. Route diagnostics through shared logging.
- Share theme and language settings between applications, store preferences in JSON, and persist window state through a SQLite-backed store.
- Reuse a registry of syntax highlighters for source code, configuration files, markup, diffs, and logs.
