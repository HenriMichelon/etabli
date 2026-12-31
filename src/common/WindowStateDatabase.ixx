module;

#include <sqlite3.h>

export module etabli.window_state_database;

import std;

export namespace etabli {
    using WindowStateConnection = std::unique_ptr<sqlite3, decltype(&sqlite3_close)>;

    WindowStateConnection openWindowStateDatabase();
    std::optional<std::pair<
        int,
        bool>>
    loadDirectorySort(const std::filesystem::path &directory);
    bool saveDirectorySort(
        const std::filesystem::path &directory,
        int column,
        bool descending);
}
