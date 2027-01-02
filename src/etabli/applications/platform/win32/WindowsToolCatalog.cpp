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
#include <propkey.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <windows.h>

module etabli.app.applications.tool_catalog;

import std;
import etabli.app.launcher_file;
import etabli.platform.win32.shell_icon;

namespace etabli {
    namespace {
        struct ShellApartment {
            HRESULT result{CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)};
            ~ShellApartment() {
                if (SUCCEEDED(result)) {
                    CoUninitialize();
                }
            }

            bool isAvailable() const { return SUCCEEDED(result) || result == RPC_E_CHANGED_MODE; }
        };

        template <typename T> using ShellPointer = std::unique_ptr<T, decltype([](T *value) { value->Release(); })>;

        std::system_error shellError(
            std::string_view operation,
            std::uint32_t code) {
            return std::system_error(
                static_cast<int>(code),
                std::system_category(),
                std::format("{} (0x{:08X})", operation, code));
        }

        std::string utf8(std::wstring_view value) {
            if (value.empty()) {
                return {};
            }
            const auto length = static_cast<int>(value.size());
            const auto size = WideCharToMultiByte(CP_UTF8, 0, value.data(), length, nullptr, 0, nullptr, nullptr);
            std::string result(size, '\0');
            WideCharToMultiByte(CP_UTF8, 0, value.data(), length, result.data(), size, nullptr, nullptr);
            return result;
        }

        std::wstring lowerCase(const std::wstring &value) {
            const auto size = LCMapStringEx(
                LOCALE_NAME_INVARIANT,
                LCMAP_LOWERCASE,
                value.c_str(),
                -1,
                nullptr,
                0,
                nullptr,
                nullptr,
                0);
            if (size <= 0) {
                return value;
            }
            std::wstring result(size, L'\0');
            LCMapStringEx(
                LOCALE_NAME_INVARIANT,
                LCMAP_LOWERCASE,
                value.c_str(),
                -1,
                result.data(),
                size,
                nullptr,
                nullptr,
                0);
            result.pop_back();
            return result;
        }

        std::wstring shellName(
            IShellItem *item,
            SIGDN format) {
            PWSTR value{};
            const auto result = item->GetDisplayName(format, &value);
            const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> name{value, CoTaskMemFree};
            return SUCCEEDED(result) && name ? name.get() : L"";
        }

        std::wstring shellProperty(
            IShellItem *item,
            const PROPERTYKEY &key) {
            IShellItem2 *rawDetails{};
            if (FAILED(item->QueryInterface(IID_PPV_ARGS(&rawDetails)))) {
                return {};
            }
            const ShellPointer<IShellItem2> details{rawDetails};
            PWSTR value{};
            const auto result = details->GetString(key, &value);
            const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> id{value, CoTaskMemFree};
            return SUCCEEDED(result) && id ? id.get() : L"";
        }

        bool hasRunAsVerb(const std::filesystem::path &target) {
            const ShellApartment apartment;
            if (!apartment.isAvailable()) {
                return false;
            }
            IShellItem *rawItem{};
            if (FAILED(SHCreateItemFromParsingName(target.c_str(), nullptr, IID_PPV_ARGS(&rawItem)))) {
                return false;
            }
            const ShellPointer<IShellItem> item{rawItem};
            IContextMenu *rawContextMenu{};
            if (FAILED(item->BindToHandler(nullptr, BHID_SFUIObject, IID_PPV_ARGS(&rawContextMenu)))) {
                return false;
            }
            const ShellPointer<IContextMenu> contextMenu{rawContextMenu};
            const std::unique_ptr<std::remove_pointer_t<HMENU>, decltype(&DestroyMenu)> menu{
                CreatePopupMenu(),
                DestroyMenu};
            if (!menu) {
                return false;
            }

            const auto result = contextMenu->QueryContextMenu(menu.get(), 0, 1, 0x7fff, CMF_EXTENDEDVERBS);
            if (FAILED(result)) {
                return false;
            }
            for (UINT_PTR offset = 0; offset < HRESULT_CODE(result); ++offset) {
                wchar_t verb[MAX_PATH]{};
                if (SUCCEEDED(
                        contextMenu
                            ->GetCommandString(offset, GCS_VERBW, nullptr, reinterpret_cast<LPSTR>(verb), MAX_PATH)) &&
                    std::wstring_view{verb} == L"runas") {
                    return true;
                }
                char ansiVerb[MAX_PATH]{};
                if (SUCCEEDED(contextMenu->GetCommandString(offset, GCS_VERBA, nullptr, ansiVerb, MAX_PATH)) &&
                    std::string_view{ansiVerb} == "runas") {
                    return true;
                }
            }
            return false;
        }

        void collectPrograms(
            std::vector<DesktopEntry> &entries,
            std::set<std::string> &seen,
            std::set<std::wstring> &appIds,
            const std::filesystem::path &directory,
            const std::string &parent) {
            std::error_code error;
            std::filesystem::directory_iterator item{
                directory,
                std::filesystem::directory_options::skip_permission_denied,
                error};
            for (; !error && item != std::filesystem::directory_iterator{}; item.increment(error)) {
                const auto &path = item->path();
                const auto attributes = GetFileAttributesW(path.c_str());
                if (attributes == INVALID_FILE_ATTRIBUTES ||
                    (attributes & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM))) {
                    continue;
                }

                const bool folder = (attributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
                const auto extension = lowerCase(path.extension().native());
                if ((folder && (attributes & FILE_ATTRIBUTE_REPARSE_POINT)) ||
                    (!folder && extension != L".lnk" && extension != L".url" && extension != L".appref-ms")) {
                    continue;
                }

                const auto id = parent + "/" + utf8(lowerCase(path.filename().native()));
                if (folder) {
                    const auto previousSize = entries.size();
                    collectPrograms(entries, seen, appIds, path, id);
                    if (entries.size() == previousSize) {
                        continue;
                    }
                }

                auto label = folder ? path.filename().native() : path.stem().native();
                std::string description;
                IShellItem *rawItem{};
                if (SUCCEEDED(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&rawItem)))) {
                    const ShellPointer<IShellItem> shellItem{rawItem};
                    if (auto display = shellName(shellItem.get(), SIGDN_NORMALDISPLAY); !display.empty()) {
                        label = std::move(display);
                    }
                    if (!folder) {
                        description = utf8(shellProperty(shellItem.get(), PKEY_Comment));
                        if (auto appId = shellProperty(shellItem.get(), PKEY_AppUserModel_ID); !appId.empty()) {
                            appIds.insert(lowerCase(appId));
                        }
                    }
                }
                if (seen.insert(id).second) {
                    if (extension == L".lnk" && description.empty()) {
                        try {
                            description = readLauncher(path).comment;
                        } catch (const std::runtime_error &) {
                        }
                    }
                    entries.push_back(
                        {folder ? DesktopEntryKind::CATEGORY : DesktopEntryKind::TOOL,
                         id,
                         utf8(label),
                         {},
                         path,
                         parent,
                         folder ? std::vector<char>{} : getShellIcon(path.native()),
                         std::move(description)});
                }
            }
        }

        void collectPackagedApplications(
            std::vector<DesktopEntry> &entries,
            std::set<std::wstring> &appIds) {
            IShellItem *rawFolder{};
            if (FAILED(SHCreateItemInKnownFolder(FOLDERID_AppsFolder, 0, nullptr, IID_PPV_ARGS(&rawFolder)))) {
                return;
            }
            const ShellPointer<IShellItem> folder{rawFolder};
            IEnumShellItems *rawItems{};
            if (FAILED(folder->BindToHandler(nullptr, BHID_EnumItems, IID_PPV_ARGS(&rawItems)))) {
                return;
            }
            const ShellPointer<IEnumShellItems> items{rawItems};
            IShellItem *rawItem{};
            while (items->Next(1, &rawItem, nullptr) == S_OK) {
                const ShellPointer<IShellItem> item{rawItem};
                const auto id = shellProperty(item.get(), PKEY_AppUserModel_ID);
                if (!id.contains(L'!')) {
                    continue;
                }
                const auto label = shellName(item.get(), SIGDN_NORMALDISPLAY);
                if (!label.empty() && appIds.insert(lowerCase(id)).second) {
                    IShellItemImageFactory *rawFactory{};
                    std::vector<char> icon;
                    if (SUCCEEDED(item->QueryInterface(IID_PPV_ARGS(&rawFactory)))) {
                        const ShellPointer<IShellItemImageFactory> factory{rawFactory};
                        icon = getShellIcon(*factory);
                    }
                    entries.push_back(
                        {DesktopEntryKind::TOOL,
                         "apps:" + utf8(lowerCase(id)),
                         utf8(label),
                         {},
                         L"shell:AppsFolder\\" + id,
                         {},
                         std::move(icon),
                         utf8(shellProperty(item.get(), PKEY_Comment))});
                }
            }
        }
    }

    std::filesystem::path ToolCatalog::getUserLauncherDirectory() {
        PWSTR value{};
        const auto result = SHGetKnownFolderPath(FOLDERID_LocalAppData, KF_FLAG_DONT_VERIFY, nullptr, &value);
        const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> directory{value, CoTaskMemFree};
        if (FAILED(result) || !directory) {
            return {};
        }
        return std::filesystem::path{directory.get()} / "Etabli" / "applications";
    }

    std::vector<std::filesystem::path> ToolCatalog::getWatchDirectories() {
        std::vector<std::filesystem::path> directories;
        for (const auto *location : {&FOLDERID_Programs, &FOLDERID_CommonPrograms}) {
            PWSTR value{};
            const auto result = SHGetKnownFolderPath(*location, KF_FLAG_DONT_VERIFY, nullptr, &value);
            const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> directory{value, CoTaskMemFree};
            if (SUCCEEDED(result) && directory) {
                directories.emplace_back(directory.get());
            }
        }
        if (auto personal = getUserLauncherDirectory(); !personal.empty()) {
            directories.push_back(std::move(personal));
        }
        return directories;
    }

    void ToolCatalog::loadPlatformEntries() {
        const ShellApartment apartment;
        if (!apartment.isAvailable()) {
            return;
        }
        std::set<std::string> seen;
        std::set<std::wstring> appIds;
        const auto personal = getUserLauncherDirectory();
        for (const auto &directory : getWatchDirectories()) {
            if (directory != personal) {
                collectPrograms(entries, seen, appIds, directory, {});
            }
        }
        std::error_code error;
        for (std::filesystem::directory_iterator item{personal, error}, end; !error && item != end;
             item.increment(error)) {
            if (lowerCase(item->path().extension().native()) != L".desktop") {
                continue;
            }
            try {
                const auto fields = readLauncher(item->path());
                if (fields.kind == LauncherKind::APPLICATION && !fields.name.empty() && !fields.target.empty()) {
                    entries.push_back(
                        {DesktopEntryKind::TOOL,
                         "desktop:" + utf8(item->path().filename().wstring()),
                         fields.name,
                         fields.icon,
                         item->path(),
                         {},
                         {},
                         fields.comment});
                }
            } catch (const std::runtime_error &) {
                continue;
            }
        }
        collectPackagedApplications(entries, appIds);
        std::ranges::sort(entries, [](const auto &left, const auto &right) {
            const auto leftName = std::filesystem::u8path(left.label).wstring();
            const auto rightName = std::filesystem::u8path(right.label).wstring();
            const auto order = CompareStringEx(
                LOCALE_NAME_USER_DEFAULT,
                NORM_IGNORECASE,
                leftName.c_str(),
                -1,
                rightName.c_str(),
                -1,
                nullptr,
                nullptr,
                0);
            return order == CSTR_EQUAL ? left.id < right.id : order == CSTR_LESS_THAN;
        });
    }

    bool ToolCatalog::canLaunchElevated(const DesktopEntry &entry) {
        if (entry.id.starts_with("apps:")) {
            return hasRunAsVerb(entry.target);
        }
        const auto extension = lowerCase(entry.target.extension().native());
        return extension == L".lnk" || extension == L".exe";
    }

    std::uint32_t ToolCatalog::launch(
        const DesktopEntry &entry,
        bool elevated) const {
        const ShellApartment apartment;
        if (!apartment.isAvailable()) {
            throw shellError("CoInitializeEx", static_cast<std::uint32_t>(apartment.result));
        }
        if (lowerCase(entry.target.extension().native()) == L".desktop") {
            const auto fields = readLauncher(entry.target);
            if (fields.kind != LauncherKind::APPLICATION || fields.target.empty()) {
                throw std::runtime_error{entry.target.string()};
            }
            auto command = std::filesystem::u8path(fields.target).wstring();
            const auto directory = std::filesystem::u8path(fields.directory);
            STARTUPINFOW startup{};
            startup.cb = sizeof(startup);
            PROCESS_INFORMATION process{};
            if (!CreateProcessW(
                    nullptr,
                    command.data(),
                    nullptr,
                    nullptr,
                    FALSE,
                    0,
                    nullptr,
                    directory.empty() ? nullptr : directory.c_str(),
                    &startup,
                    &process)) {
                throw shellError("CreateProcessW", GetLastError());
            }
            CloseHandle(process.hThread);
            CloseHandle(process.hProcess);
            return process.dwProcessId;
        }
        if (!elevated && entry.id.starts_with("apps:")) {
            IApplicationActivationManager *rawManager{};
            const auto createResult = CoCreateInstance(
                CLSID_ApplicationActivationManager,
                nullptr,
                CLSCTX_LOCAL_SERVER,
                IID_PPV_ARGS(&rawManager));
            if (FAILED(createResult)) {
                throw shellError(
                    "CoCreateInstance(IApplicationActivationManager)",
                    static_cast<std::uint32_t>(createResult));
            }
            const ShellPointer<IApplicationActivationManager> manager{rawManager};
            CoAllowSetForegroundWindow(manager.get(), nullptr);
            constexpr std::wstring_view appsFolderPrefix = L"shell:AppsFolder\\";
            DWORD processId{};
            const auto launchResult = manager->ActivateApplication(
                entry.target.c_str() + appsFolderPrefix.size(),
                nullptr,
                AO_NONE,
                &processId);
            if (FAILED(launchResult)) {
                throw shellError("ActivateApplication", static_cast<std::uint32_t>(launchResult));
            }
            return processId;
        }
        SHELLEXECUTEINFOW request{};
        request.cbSize = sizeof(request);
        request.fMask = SEE_MASK_FLAG_NO_UI | SEE_MASK_NOCLOSEPROCESS | SEE_MASK_NOASYNC;
        request.lpVerb = elevated ? L"runas" : nullptr;
        request.lpFile = entry.target.c_str();
        request.nShow = SW_SHOWNORMAL;

        if (!ShellExecuteExW(&request)) {
            throw shellError("ShellExecuteExW", GetLastError());
        }
        const std::unique_ptr<void, decltype([](void *handle) { CloseHandle(handle); })> process{request.hProcess};
        return process ? GetProcessId(process.get()) : 0;
    }

    std::vector<std::string> ToolCatalog::getWindowApplicationIds(const DesktopEntry &entry) const {
        if (entry.id.starts_with("apps:")) {
            return {entry.id.substr(5)};
        }
        const ShellApartment apartment;
        if (!apartment.isAvailable()) {
            return {};
        }
        std::vector<std::string> ids;
        IShellItem *rawItem{};
        if (SUCCEEDED(SHCreateItemFromParsingName(entry.target.c_str(), nullptr, IID_PPV_ARGS(&rawItem)))) {
            const ShellPointer<IShellItem> item{rawItem};
            if (const auto id = shellProperty(item.get(), PKEY_AppUserModel_ID); !id.empty()) {
                ids.push_back(utf8(lowerCase(id)));
            }
        }
        IShellLinkW *rawLink{};
        if (SUCCEEDED(CoCreateInstance(CLSID_ShellLink, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&rawLink)))) {
            const ShellPointer<IShellLinkW> link{rawLink};
            IPersistFile *rawFile{};
            if (SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&rawFile)))) {
                const ShellPointer<IPersistFile> file{rawFile};
                if (SUCCEEDED(file->Load(entry.target.c_str(), STGM_READ))) {
                    std::wstring target(32768, L'\0');
                    if (SUCCEEDED(link->GetPath(target.data(), static_cast<int>(target.size()), nullptr, 0))) {
                        target.resize(std::char_traits<wchar_t>::length(target.c_str()));
                        if (!target.empty()) {
                            ids.push_back(utf8(lowerCase(target)));
                        }
                    }
                }
            }
        }
        return ids;
    }
}
