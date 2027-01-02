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
module etabli.ui.dialog;

import vireo;
import etabli.context;
import etabli.utils;

namespace etabli::ui {

    std::wstring utf8ToWide(const std::string &text) {
        if (text.empty()) return {};
        const auto size = MultiByteToWideChar(
            CP_UTF8,
            MB_ERR_INVALID_CHARS,
            text.data(),
            static_cast<int>(text.size()),
            nullptr,
            0);
        if (!size) throw std::invalid_argument("Invalid UTF-8 in file dialog");
        std::wstring wide(size, L'\0');
        MultiByteToWideChar(
            CP_UTF8,
            MB_ERR_INVALID_CHARS,
            text.data(),
            static_cast<int>(text.size()),
            wide.data(),
            size);
        return wide;
    }

    std::string to_string(const wchar_t *text) {
        const auto size = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, -1, nullptr, 0, nullptr, nullptr);
        if (!size) throw std::runtime_error("Cannot encode file dialog path");
        std::string utf8(size, '\0');
        WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, -1, utf8.data(), size, nullptr, nullptr);
        utf8.pop_back();
        return utf8;
    }

    std::wstring toSpecPatterns(const std::string &patterns) {
        auto spec = std::wstring{};
        for (const auto extension : std::views::split(patterns, ';')) {
            if (!spec.empty()) {
                spec += L";";
            }
            spec += L"*." + utf8ToWide(std::string{extension.begin(), extension.end()});
        }
        return spec.empty() ? L"*.*" : spec;
    }

    std::string showOpenDialog(
        const NativeWindow &parent,
        const std::vector<OpenFileDialog::Filter> &filters,
        const std::string &defaultLocation,
        const bool directories,
        const std::string &title) {
        auto path = std::string{};
        if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE))) {
            std::cerr << "OpenFileDialog : can't initialize COM\n";
            return path;
        }
        IFileOpenDialog *dialog{nullptr};
        if (SUCCEEDED(CoCreateInstance(
                CLSID_FileOpenDialog,
                nullptr,
                CLSCTX_ALL,
                IID_IFileOpenDialog,
                reinterpret_cast<void **>(&dialog)))) {
            if (!title.empty()) {
                dialog->SetTitle(utf8ToWide(title).c_str());
            }
            auto options = DWORD{0};
            dialog->GetOptions(&options);
            dialog->SetOptions(options | (directories ? FOS_PICKFOLDERS : FOS_FILEMUSTEXIST));
            auto names = std::vector<std::wstring>{};
            auto patterns = std::vector<std::wstring>{};
            auto specs = std::vector<COMDLG_FILTERSPEC>{};
            if (!directories) {
                names.reserve(filters.size());
                patterns.reserve(filters.size());
                specs.reserve(filters.size());
                for (const auto &filter : filters) {
                    names.push_back(utf8ToWide(filter.name));
                    patterns.push_back(toSpecPatterns(filter.patterns));
                    specs.push_back({names.back().c_str(), patterns.back().c_str()});
                }
                if (!specs.empty()) {
                    dialog->SetFileTypes(static_cast<UINT>(specs.size()), specs.data());
                }
            }
            if (!defaultLocation.empty()) {
                IShellItem *folder{nullptr};
                if (SUCCEEDED(SHCreateItemFromParsingName(
                        utf8ToWide(defaultLocation).c_str(),
                        nullptr,
                        IID_IShellItem,
                        reinterpret_cast<void **>(&folder)))) {
                    dialog->SetFolder(folder);
                    folder->Release();
                }
            }
            if (SUCCEEDED(dialog->Show(static_cast<HWND>(parent.handles().window)))) {
                IShellItem *item{nullptr};
                if (SUCCEEDED(dialog->GetResult(&item))) {
                    PWSTR selected{nullptr};
                    if (SUCCEEDED(item->GetDisplayName(SIGDN_FILESYSPATH, &selected))) {
                        path = to_string(selected);
                        CoTaskMemFree(selected);
                    }
                    item->Release();
                }
            }
            dialog->Release();
        } else {
            std::cerr << "OpenFileDialog : can't create the common item dialog\n";
        }
        CoUninitialize();
        return path;
    }

    void OpenFileDialog::openFile(
        const NativeWindow &parent,
        const SelectCallback &callback,
        const std::vector<Filter> &filters,
        const std::string &defaultLocation,
        const std::string &title) {
        const auto path = showOpenDialog(parent, filters, defaultLocation, false, title);
        ctx().defer.push([callback, path] { callback(path); });
    }

    void OpenFileDialog::openDirectory(
        const NativeWindow &parent,
        const SelectCallback &callback,
        const std::string &defaultLocation,
        const std::string &title) {
        const auto path = showOpenDialog(parent, {}, defaultLocation, true, title);
        ctx().defer.push([callback, path] { callback(path); });
    }

}
