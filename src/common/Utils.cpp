/*
 * GNU LGPL v3 with AI Restrictions
 * Copyright (c) 2026-present, Henri Michelon
 *
 * This software is licensed under the GNU Lesser General Public
 * License version 3 (LGPL v3), with additional restrictions
 * prohibiting its use for training or improving artificial
 * intelligence and machine learning systems.
 *
 * Commercial use, modification, and redistribution are permitted,
 * subject to the terms and conditions of the license.
 *
 * This software is provided "AS IS", without warranty of any kind.
 *
 * See the LICENSE file at the root of this repository for
 * the complete license terms and conditions.
 */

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
