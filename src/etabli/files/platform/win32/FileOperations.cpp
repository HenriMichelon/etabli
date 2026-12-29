module;
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <shellapi.h>
#include <shlobj.h>
#include <windows.h>

module etabli.app.file_operations;

import std;
import etabli.locale;

namespace etabli {
    std::error_code renameWithoutReplacement(
        const std::filesystem::path &source,
        const std::filesystem::path &target) {
        if (MoveFileExW(source.c_str(), target.c_str(), 0)) {
            return {};
        }
        const auto error = GetLastError();
        if (error == ERROR_NOT_SAME_DEVICE) {
            return std::make_error_code(std::errc::cross_device_link);
        }
        return {static_cast<int>(error), std::system_category()};
    }

    void openFile(const std::filesystem::path &path) {
        const auto result = ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        if (reinterpret_cast<std::intptr_t>(result) <= 32) {
            throw std::runtime_error{_T("etabli_launch_failed")};
        }
    }

    std::vector<std::string> listTrash(bool showHiddenFiles) {
        const auto check = [](HRESULT result) {
            if (FAILED(result)) {
                throw std::runtime_error{_T("etabli_trash_read_failed")};
            }
        };
        const auto initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (initialized != RPC_E_CHANGED_MODE) {
            check(initialized);
        }
        const auto uninitialize = [initialized](const HRESULT *) {
            if (SUCCEEDED(initialized)) {
                CoUninitialize();
            }
        };
        const std::unique_ptr<const HRESULT, decltype(uninitialize)> apartment{&initialized, uninitialize};

        const auto release = [](auto *object) { object->Release(); };
        const auto freeMemory = [](void *memory) { CoTaskMemFree(memory); };
        PIDLIST_ABSOLUTE rawTrash{};
        check(SHGetFolderLocation(nullptr, CSIDL_BITBUCKET, nullptr, 0, &rawTrash));
        const std::unique_ptr<std::remove_pointer_t<PIDLIST_ABSOLUTE>, decltype(freeMemory)> trash{
            rawTrash,
            freeMemory};

        IShellFolder *rawDesktop{};
        check(SHGetDesktopFolder(&rawDesktop));
        const std::unique_ptr<IShellFolder, decltype(release)> desktop{rawDesktop, release};
        IShellFolder *rawFolder{};
        check(desktop->BindToObject(trash.get(), nullptr, IID_PPV_ARGS(&rawFolder)));
        const std::unique_ptr<IShellFolder, decltype(release)> folder{rawFolder, release};

        DWORD flags = SHCONTF_FOLDERS | SHCONTF_NONFOLDERS;
        if (showHiddenFiles) {
            flags |= SHCONTF_INCLUDEHIDDEN | SHCONTF_INCLUDESUPERHIDDEN;
        }
        IEnumIDList *rawItems{};
        check(folder->EnumObjects(nullptr, flags, &rawItems));
        const std::unique_ptr<IEnumIDList, decltype(release)> items{rawItems, release};
        std::vector<std::string> entries;
        if (!items) {
            return entries;
        }
        while (true) {
            PITEMID_CHILD rawChild{};
            const auto result = items->Next(1, &rawChild, nullptr);
            check(result);
            if (result == S_FALSE) {
                break;
            }
            const std::unique_ptr<std::remove_pointer_t<PITEMID_CHILD>, decltype(freeMemory)> child{
                rawChild,
                freeMemory};
            IShellItem *rawItem{};
            check(SHCreateItemWithParent(trash.get(), folder.get(), child.get(), IID_PPV_ARGS(&rawItem)));
            const std::unique_ptr<IShellItem, decltype(release)> item{rawItem, release};
            PWSTR rawName{};
            check(item->GetDisplayName(SIGDN_NORMALDISPLAY, &rawName));
            const std::unique_ptr<wchar_t, decltype(freeMemory)> name{rawName, freeMemory};
            const auto utf8 = std::filesystem::path{name.get()}.u8string();
            entries.emplace_back(utf8.begin(), utf8.end());
        }
        return entries;
    }

    void trashFile(const std::filesystem::path &path) {
        const auto initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (FAILED(initialized)) {
            throw std::runtime_error{_T("etabli_trash_failed")};
        }

        IFileOperation *operation{};
        auto result = CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&operation));
        if (SUCCEEDED(result)) {
            IShellItem *item{};
            result = SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&item));
            if (SUCCEEDED(result)) {
                result = operation->SetOperationFlags(FOFX_RECYCLEONDELETE | FOF_NOERRORUI | FOF_SILENT);
                if (SUCCEEDED(result)) {
                    result = operation->DeleteItem(item, nullptr);
                }
                if (SUCCEEDED(result)) {
                    result = operation->PerformOperations();
                }
                if (SUCCEEDED(result)) {
                    BOOL aborted{};
                    result = operation->GetAnyOperationsAborted(&aborted);
                    if (aborted) {
                        result = E_ABORT;
                    }
                }
                item->Release();
            }
            operation->Release();
        }
        CoUninitialize();
        if (FAILED(result)) {
            throw std::runtime_error{_T("etabli_trash_failed")};
        }
    }
}
