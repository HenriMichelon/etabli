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
#include <shobjidl.h>
#include <windows.h>

module etabli.app.launcher_file;

import std;
import etabli.app.file_operations;

namespace etabli {
    namespace {
        template <typename T> using ComPointer = std::unique_ptr<T, decltype([](T *value) { value->Release(); })>;

        void requireSuccess(HRESULT result) {
            if (FAILED(result)) {
                throw std::system_error{static_cast<int>(result), std::system_category()};
            }
        }

        std::string utf8(const std::wstring &value) {
            const auto bytes = std::filesystem::path{value}.u8string();
            return {bytes.begin(), bytes.end()};
        }

        std::wstring wide(std::string_view value) { return std::filesystem::u8path(value).wstring(); }

        struct ShellLink {
            HRESULT apartment{CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)};
            ComPointer<IShellLinkW> link;
            ComPointer<IPersistFile> persistence;

            ~ShellLink() {
                persistence.reset();
                link.reset();
                if (SUCCEEDED(apartment)) {
                    CoUninitialize();
                }
            }

            void load(const std::filesystem::path &file) {
                if (apartment != RPC_E_CHANGED_MODE) {
                    requireSuccess(apartment);
                }
                IShellLinkW *shellLink{};
                requireSuccess(
                    CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&shellLink)));
                link.reset(shellLink);
                IPersistFile *persistFile{};
                requireSuccess(link->QueryInterface(IID_PPV_ARGS(&persistFile)));
                persistence.reset(persistFile);
                requireSuccess(persistence->Load(file.c_str(), STGM_READ));
            }
        };

        std::wstring readInternetField(
            const std::filesystem::path &file,
            const wchar_t *key) {
            std::wstring value(32768, L'\0');
            value.resize(GetPrivateProfileStringW(
                L"InternetShortcut",
                key,
                L"",
                value.data(),
                static_cast<DWORD>(value.size()),
                file.c_str()));
            return value;
        }

        void writeInternetField(
            const std::filesystem::path &file,
            const wchar_t *key,
            const std::wstring &value) {
            if (!WritePrivateProfileStringW(L"InternetShortcut", key, value.c_str(), file.c_str())) {
                throw std::system_error{static_cast<int>(GetLastError()), std::system_category()};
            }
        }

        std::filesystem::path shortcutDestination(
            const std::filesystem::path &file,
            const std::string &name) {
            const auto stem = std::filesystem::u8path(name);
            if (stem != stem.filename() || name.find_first_of("<>:\"/\\|?*") != std::string::npos || name.empty() ||
                name.back() == '.' || name.back() == ' ') {
                throw std::invalid_argument{name};
            }
            if (CompareStringOrdinal(stem.c_str(), -1, file.stem().c_str(), -1, TRUE) == CSTR_EQUAL) {
                return file;
            }
            return file.parent_path() / (stem.native() + file.extension().native());
        }
    }

    LauncherFields readWindowsShortcut(
        const std::filesystem::path &file,
        LauncherKind kind) {
        LauncherFields fields{.kind = kind, .name = utf8(file.stem().wstring())};
        if (kind == LauncherKind::INTERNET_SHORTCUT) {
            fields.target = utf8(readInternetField(file, L"URL"));
            fields.icon = utf8(readInternetField(file, L"IconFile"));
            const auto index = readInternetField(file, L"IconIndex");
            if (!index.empty()) {
                fields.iconIndex = static_cast<int>(std::wcstol(index.c_str(), nullptr, 10));
            }
            if (fields.target.empty()) {
                throw std::runtime_error{file.string()};
            }
            return fields;
        }
        ShellLink source;
        source.load(file);
        std::array<wchar_t, 32768> buffer{};
        const auto read = [&](auto getter) {
            buffer.front() = L'\0';
            requireSuccess(getter(buffer.data(), static_cast<int>(buffer.size())));
            return utf8(buffer.data());
        };
        fields.target = read(
            [&](auto *text, int size) { return source.link->GetPath(text, size, nullptr, SLGP_RAWPATH); });
        fields.arguments = read([&](auto *text, int size) { return source.link->GetArguments(text, size); });
        fields.comment = read([&](auto *text, int size) { return source.link->GetDescription(text, size); });
        fields.directory = read([&](auto *text, int size) { return source.link->GetWorkingDirectory(text, size); });
        fields.icon = read(
            [&](auto *text, int size) { return source.link->GetIconLocation(text, size, &fields.iconIndex); });
        return fields;
    }

    std::filesystem::path writeWindowsShortcut(
        const std::filesystem::path &file,
        const LauncherFields &fields) {
        const auto destination = shortcutDestination(file, fields.name);
        const auto temporary = file.parent_path() /
                               (L"Etabli-" + std::to_wstring(std::random_device{}()) + file.extension().native());
        if (!std::filesystem::copy_file(file, temporary)) {
            throw std::runtime_error{temporary.string()};
        }
        try {
            if (fields.kind == LauncherKind::INTERNET_SHORTCUT) {
                writeInternetField(temporary, L"URL", wide(fields.target));
                writeInternetField(temporary, L"IconFile", wide(fields.icon));
                writeInternetField(temporary, L"IconIndex", std::to_wstring(fields.iconIndex));
            } else {
                ShellLink source;
                source.load(temporary);
                const auto existing = readWindowsShortcut(file, fields.kind);
                if (existing.target != fields.target) {
                    requireSuccess(source.link->SetPath(wide(fields.target).c_str()));
                }
                if (existing.arguments != fields.arguments) {
                    requireSuccess(source.link->SetArguments(wide(fields.arguments).c_str()));
                }
                if (existing.comment != fields.comment) {
                    requireSuccess(source.link->SetDescription(wide(fields.comment).c_str()));
                }
                if (existing.directory != fields.directory) {
                    requireSuccess(source.link->SetWorkingDirectory(wide(fields.directory).c_str()));
                }
                if (existing.icon != fields.icon) {
                    requireSuccess(source.link->SetIconLocation(wide(fields.icon).c_str(), fields.iconIndex));
                }
                requireSuccess(source.persistence->Save(temporary.c_str(), TRUE));
            }
            if (destination == file) {
                std::filesystem::rename(temporary, file);
            } else {
                const auto error = renameWithoutReplacement(temporary, destination);
                if (error) {
                    throw std::filesystem::filesystem_error{"Shortcut", destination, error};
                }
                try {
                    std::filesystem::remove(file);
                } catch (...) {
                    std::error_code ignored;
                    std::filesystem::remove(destination, ignored);
                    throw;
                }
            }
        } catch (...) {
            std::error_code ignored;
            std::filesystem::remove(temporary, ignored);
            throw;
        }
        return destination;
    }
}
