module;

#ifdef _WIN32
#include <windows.h>
#endif

module etabli.utils;

import std;

namespace etabli {
    const std::filesystem::path &getResourceDirectory() {
        static const auto directory = [] {
#ifdef _WIN32
            std::wstring path(MAX_PATH, L'\0');
            for (;;) {
                const auto size = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
                if (size == 0) {
                    throw std::system_error(
                        static_cast<int>(GetLastError()),
                        std::system_category(),
                        "Cannot locate the executable");
                }
                if (size < path.size()) {
                    path.resize(size);
                    return std::filesystem::path{path}.parent_path().parent_path();
                }
                path.resize(path.size() * 2);
            }
#else
            return std::filesystem::read_symlink("/proc/self/exe").parent_path().parent_path();
#endif
        }();
        return directory;
    }
}
