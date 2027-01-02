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
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <shellapi.h>
#include <shlobj.h>
#include <shlwapi.h>
#include <shobjidl.h>
#include <windows.h>

module etabli.app.file_operations;

import std;
import etabli.locale;
import etabli.platform.win32.shell_icon;

namespace etabli {
    namespace {
        constexpr auto release = [](auto *object) { object->Release(); };
        void openShellTarget(const wchar_t *target) {
            const auto result = ShellExecuteW(nullptr, L"open", target, nullptr, nullptr, SW_SHOWNORMAL);
            if (reinterpret_cast<std::intptr_t>(result) <= 32) {
                throw std::runtime_error{_T("etabli_launch_failed")};
            }
        }

        constexpr auto freeMemory = [](void *memory) { CoTaskMemFree(memory); };

        std::wstring associationString(
            IQueryAssociations &query,
            ASSOCSTR property) {
            DWORD length{};
            if (query.GetString(ASSOCF_NONE, property, L"open", nullptr, &length) != S_FALSE || length <= 1) {
                return {};
            }
            std::wstring value(length, L'\0');
            if (query.GetString(ASSOCF_NONE, property, L"open", value.data(), &length) != S_OK) {
                return {};
            }
            value.resize(std::char_traits<wchar_t>::length(value.c_str()));
            return value;
        }

        std::string trashDeletionDate(IShellItem *item) {
            constexpr PROPERTYKEY dateDeleted{
                {0x9b174b33, 0x40ff, 0x11d2, {0xa2, 0x7e, 0x00, 0xc0, 0x4f, 0xc3, 0x08, 0x71}},
                3};
            IShellItem2 *rawProperties{};
            if (FAILED(item->QueryInterface(IID_PPV_ARGS(&rawProperties)))) {
                return {};
            }
            const std::unique_ptr<IShellItem2, decltype(release)> properties{rawProperties, release};
            FILETIME timestamp{};
            SYSTEMTIME utc{};
            SYSTEMTIME local{};
            if (FAILED(properties->GetFileTime(dateDeleted, &timestamp)) ||
                (timestamp.dwLowDateTime == 0 && timestamp.dwHighDateTime == 0) ||
                !FileTimeToSystemTime(&timestamp, &utc) || !SystemTimeToTzSpecificLocalTime(nullptr, &utc, &local)) {
                return {};
            }
            return std::format(
                "{:04}-{:02}-{:02} {:02}:{:02}:{:02}",
                local.wYear,
                local.wMonth,
                local.wDay,
                local.wHour,
                local.wMinute,
                local.wSecond);
        }

        void checkShellResult(
            HRESULT result,
            const char *message) {
            if (FAILED(result)) {
                throw std::runtime_error{_T(message)};
            }
        }

        auto initializeShell(const char *message) {
            const auto result = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
            if (result != RPC_E_CHANGED_MODE) {
                checkShellResult(result, message);
            }
            static const char apartmentToken{};
            auto uninitialize = [](const char *) { CoUninitialize(); };
            return std::unique_ptr<const char, decltype(uninitialize)>{
                SUCCEEDED(result) ? &apartmentToken : nullptr,
                uninitialize};
        }

        void deleteShellItem(
            IShellItem *item,
            DWORD flags,
            const char *message) {
            IFileOperation *rawOperation{};
            checkShellResult(
                CoCreateInstance(CLSID_FileOperation, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&rawOperation)),
                message);
            const std::unique_ptr<IFileOperation, decltype(release)> operation{rawOperation, release};
            checkShellResult(operation->SetOperationFlags(flags), message);
            checkShellResult(operation->DeleteItem(item, nullptr), message);
            checkShellResult(operation->PerformOperations(), message);
            BOOL aborted{};
            checkShellResult(operation->GetAnyOperationsAborted(&aborted), message);
            if (aborted) {
                checkShellResult(E_ABORT, message);
            }
        }

        void applyTrashAction(
            PCIDLIST_ABSOLUTE identifier,
            TrashAction action) {
            const auto message = action == TrashAction::RESTORE ? "etabli_trash_restore_failed"
                                                                : "etabli_trash_delete_failed";
            const auto apartment = initializeShell(message);
            if (action == TrashAction::RESTORE) {
                IShellFolder *rawParent{};
                PCUITEMID_CHILD child{};
                checkShellResult(SHBindToParent(identifier, IID_PPV_ARGS(&rawParent), &child), message);
                const std::unique_ptr<IShellFolder, decltype(release)> parent{rawParent, release};
                IContextMenu *rawMenu{};
                checkShellResult(
                    parent->GetUIObjectOf(
                        nullptr,
                        1,
                        &child,
                        IID_IContextMenu,
                        nullptr,
                        reinterpret_cast<void **>(&rawMenu)),
                    message);
                const std::unique_ptr<IContextMenu, decltype(release)> menu{rawMenu, release};
                CMINVOKECOMMANDINFO command{};
                command.cbSize = sizeof(command);
                command.fMask = CMIC_MASK_NOASYNC;
                command.lpVerb = "undelete";
                command.nShow = SW_SHOWNORMAL;
                checkShellResult(menu->InvokeCommand(&command), message);
                return;
            }

            IShellItem *rawItem{};
            checkShellResult(SHCreateItemFromIDList(identifier, IID_PPV_ARGS(&rawItem)), message);
            const std::unique_ptr<IShellItem, decltype(release)> item{rawItem, release};
            deleteShellItem(item.get(), FOF_NOCONFIRMATION | FOF_NOERRORUI | FOF_SILENT | FOFX_EARLYFAILURE, message);
        }
    }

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

    std::string fileTypeDisplayName(const std::filesystem::path &path) {
        const auto extension = path.extension();
        if (extension.empty()) {
            return {};
        }
        const auto initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        if (FAILED(initialized) && initialized != RPC_E_CHANGED_MODE) {
            return {};
        }
        SHFILEINFOW info{};
        const auto result = SHGetFileInfoW(
            extension.c_str(),
            FILE_ATTRIBUTE_NORMAL,
            &info,
            sizeof(info),
            SHGFI_TYPENAME | SHGFI_USEFILEATTRIBUTES);
        if (SUCCEEDED(initialized)) {
            CoUninitialize();
        }
        return result ? fileDisplayName(info.szTypeName) : std::string{};
    }

    namespace {
        std::wstring registryString(
            HKEY hive,
            const wchar_t *key,
            const wchar_t *value) {
            DWORD bytes{};
            if (RegGetValueW(hive, key, value, RRF_RT_REG_SZ, nullptr, nullptr, &bytes) != ERROR_SUCCESS ||
                bytes < sizeof(wchar_t)) {
                return {};
            }
            std::wstring text(bytes / sizeof(wchar_t), L'\0');
            if (RegGetValueW(hive, key, value, RRF_RT_REG_SZ, nullptr, text.data(), &bytes) != ERROR_SUCCESS) {
                return {};
            }
            text.resize(std::char_traits<wchar_t>::length(text.c_str()));
            return text;
        }

        std::vector<InstalledFileApplication> protocolApplications(const std::wstring &protocol) {
            auto result = std::vector<InstalledFileApplication>{};
            for (const auto hive : {HKEY_CURRENT_USER, HKEY_LOCAL_MACHINE}) {
                constexpr auto registered = L"Software\\RegisteredApplications";
                HKEY rawKey{};
                if (RegOpenKeyExW(hive, registered, 0, KEY_QUERY_VALUE, &rawKey) != ERROR_SUCCESS) {
                    continue;
                }
                const std::unique_ptr<std::remove_pointer_t<HKEY>, decltype(&RegCloseKey)> key{rawKey, RegCloseKey};
                for (DWORD index = 0;; ++index) {
                    std::wstring name(16384, L'\0');
                    auto length = static_cast<DWORD>(name.size());
                    const auto status = RegEnumValueW(
                        key.get(),
                        index,
                        name.data(),
                        &length,
                        nullptr,
                        nullptr,
                        nullptr,
                        nullptr);
                    if (status == ERROR_MORE_DATA) {
                        continue;
                    }
                    if (status != ERROR_SUCCESS) {
                        break;
                    }
                    name.resize(length);
                    const auto capabilities = registryString(hive, registered, name.c_str());
                    if (capabilities.empty()) {
                        continue;
                    }
                    const auto urls = capabilities + L"\\URLAssociations";
                    const auto progId = registryString(hive, urls.c_str(), protocol.c_str());
                    if (progId.empty()) {
                        continue;
                    }
                    auto id = fileDisplayName(progId);
                    if (!std::ranges::contains(result, id, &InstalledFileApplication::id)) {
                        result.push_back({std::move(id), fileDisplayName(name)});
                    }
                }
            }
            return result;
        }

        std::wstring associationKey(const std::string &type) {
            if (type.starts_with("x-scheme-handler/")) {
                return std::filesystem::u8path(type.substr(std::string_view{"x-scheme-handler/"}.size())).wstring();
            }
            return std::filesystem::u8path(type).wstring();
        }
    }

    std::vector<std::string> registeredFileTypes() {
        std::vector<std::string> types;
        for (DWORD index = 0;; ++index) {
            wchar_t key[256];
            DWORD length = static_cast<DWORD>(std::size(key));
            const auto
                result = RegEnumKeyExW(HKEY_CLASSES_ROOT, index, key, &length, nullptr, nullptr, nullptr, nullptr);
            if (result == ERROR_NO_MORE_ITEMS) {
                break;
            }
            if (result == ERROR_SUCCESS && length > 1 && key[0] == L'.') {
                types.push_back(fileDisplayName(key));
            } else if (result != ERROR_SUCCESS && result != ERROR_MORE_DATA) {
                break;
            }
        }
        std::ranges::sort(types);
        return types;
    }

    std::string systemFileApplication(const std::string &type) {
        const auto apartment = initializeShell("etabli_default_application_failed");
        IQueryAssociations *rawQuery{};
        if (FAILED(AssocCreate(CLSID_QueryAssociations, IID_PPV_ARGS(&rawQuery)))) {
            return {};
        }
        const std::unique_ptr<IQueryAssociations, decltype(release)> query{rawQuery, release};
        const auto key = associationKey(type);
        if (FAILED(query->Init(ASSOCF_NONE, key.c_str(), nullptr, nullptr))) {
            return {};
        }
        return fileDisplayName(associationString(*query, ASSOCSTR_FRIENDLYAPPNAME));
    }

    std::vector<InstalledFileApplication> installedFileApplications(const std::string &type) {
        if (type == DIRECTORY_APPLICATION) {
            return {{"explorer.exe", "Windows Explorer"}};
        }
        if (type == TERMINAL_APPLICATION) {
            std::vector<InstalledFileApplication> terminals;
            for (const auto *name : {L"wt.exe", L"cmd.exe", L"powershell.exe"}) {
                if (SearchPathW(nullptr, name, nullptr, 0, nullptr, nullptr)) {
                    const auto label = fileDisplayName(name);
                    terminals.push_back({label, label});
                }
            }
            return terminals;
        }
        const auto key = associationKey(type);
        if (type == WEB_APPLICATION || type == MAIL_APPLICATION) {
            return protocolApplications(key);
        }
        const auto apartment = initializeShell("etabli_default_application_failed");
        IEnumAssocHandlers *rawHandlers{};
        if (FAILED(SHAssocEnumHandlers(key.c_str(), ASSOC_FILTER_NONE, &rawHandlers)) || !rawHandlers) {
            return {};
        }
        const std::unique_ptr<IEnumAssocHandlers, decltype(release)> handlers{rawHandlers, release};
        std::vector<InstalledFileApplication> applications;
        IAssocHandler *rawHandler{};
        ULONG fetched{};
        while (handlers->Next(1, &rawHandler, &fetched) == S_OK) {
            const std::unique_ptr<IAssocHandler, decltype(release)> handler{rawHandler, release};
            PWSTR rawId{};
            PWSTR rawLabel{};
            handler->GetName(&rawId);
            handler->GetUIName(&rawLabel);
            const std::unique_ptr<wchar_t, decltype(freeMemory)> id{rawId, freeMemory};
            const std::unique_ptr<wchar_t, decltype(freeMemory)> label{rawLabel, freeMemory};
            if (id && *id && label && *label) {
                applications.push_back({fileDisplayName(id.get()), fileDisplayName(label.get())});
            }
        }
        return applications;
    }

    std::string fileAssociationType(const std::filesystem::path &path) {
        auto extension = path.extension().wstring();
        if (!extension.empty()) {
            CharLowerBuffW(extension.data(), static_cast<DWORD>(extension.size()));
        }
        return fileDisplayName(extension);
    }

    bool launchFileApplication(
        const std::string &type,
        const std::string &id,
        const std::string &target) {
        const auto applications = installedFileApplications(type);
        if (!std::ranges::contains(applications, id, &InstalledFileApplication::id)) {
            return false;
        }
        const auto application = std::filesystem::u8path(id).wstring();
        const auto argument = std::filesystem::u8path(target).wstring();
        const auto parameters = L""
                                " + argument + L"
                                "";
        SHELLEXECUTEINFOW execution{};
        execution.cbSize = sizeof(execution);
        execution.lpVerb = L"open";
        execution.nShow = SW_SHOWNORMAL;
        if (argument.empty() || std::filesystem::path{application}.extension() == L".exe") {
            execution.lpFile = application.c_str();
            execution.lpParameters = argument.empty() ? nullptr : parameters.c_str();
        } else {
            execution.fMask = SEE_MASK_CLASSNAME;
            execution.lpClass = application.c_str();
            execution.lpFile = argument.c_str();
        }
        if (!ShellExecuteExW(&execution)) {
            throw std::runtime_error{_T("etabli_launch_failed")};
        }
        return true;
    }

    void openFile(const std::filesystem::path &path) {
        if (!launchPreferredApplication(fileAssociationType(path), fileDisplayName(path))) {
            openShellTarget(path.c_str());
        }
    }

    void openWebUrl(std::string_view url) {
        const auto type = url.starts_with("mailto:") ? MAIL_APPLICATION : WEB_APPLICATION;
        if (!launchPreferredApplication(type, std::string{url})) {
            openShellTarget(std::filesystem::u8path(url).c_str());
        }
    }

    void openTerminal() {
        if (!launchPreferredApplication(TERMINAL_APPLICATION, {})) {
            openShellTarget(L"cmd.exe");
        }
    }

    std::vector<FileApplication> listFileApplications(const std::filesystem::path &path) {
        const auto extension = path.extension();
        if (extension.empty()) {
            return {};
        }
        constexpr auto message = "etabli_launch_failed";
        const std::shared_ptr<const char> apartment{initializeShell(message)};
        IEnumAssocHandlers *rawHandlers{};
        const auto enumeration = SHAssocEnumHandlers(extension.c_str(), ASSOC_FILTER_NONE, &rawHandlers);
        if (enumeration == HRESULT_FROM_WIN32(ERROR_NO_ASSOCIATION)) {
            return {};
        }
        checkShellResult(enumeration, message);
        const std::unique_ptr<IEnumAssocHandlers, decltype(release)> handlers{rawHandlers, release};
        if (!handlers) {
            return {};
        }

        std::vector<FileApplication> applications;
        IAssocHandler *rawHandler{};
        ULONG fetched{};
        HRESULT result{};
        while ((result = handlers->Next(1, &rawHandler, &fetched)) == S_OK) {
            const std::shared_ptr<IAssocHandler> handler{rawHandler, [apartment](IAssocHandler *value) {
                                                             release(value);
                                                             static_cast<void>(apartment);
                                                         }};
            PWSTR rawLabel{};
            const auto labelResult = handler->GetUIName(&rawLabel);
            const std::unique_ptr<wchar_t, decltype(freeMemory)> label{rawLabel, freeMemory};
            if (FAILED(labelResult) || !label || !*label.get()) {
                continue;
            }
            applications.push_back(
                {fileDisplayName(label.get()), [handler, path] {
                     IShellItem *rawItem{};
                     checkShellResult(
                         SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&rawItem)),
                         message);
                     const std::unique_ptr<IShellItem, decltype(release)> item{rawItem, release};
                     IDataObject *rawData{};
                     checkShellResult(item->BindToHandler(nullptr, BHID_DataObject, IID_PPV_ARGS(&rawData)), message);
                     const std::unique_ptr<IDataObject, decltype(release)> data{rawData, release};
                     checkShellResult(handler->Invoke(data.get()), message);
                 }});
        }
        checkShellResult(result, message);
        return applications;
    }

    FileAssociations readFileAssociations(const std::filesystem::path &path) {
        constexpr auto message = "etabli_default_application_failed";
        FileAssociations associations;
        associations.typeLabel = fileTypeDisplayName(path);
        if (associations.typeLabel.empty()) {
            associations.typeLabel = fileDisplayName(path.extension());
        }
        associations.openSystemSettings = [] {
            const auto
                result = ShellExecuteW(nullptr, L"open", L"ms-settings:defaultapps", nullptr, nullptr, SW_SHOWNORMAL);
            if (reinterpret_cast<std::intptr_t>(result) <= 32) {
                throw std::runtime_error{_T("etabli_default_application_system_failed")};
            }
        };

        const auto apartment = initializeShell(message);
        IShellItem *rawItem{};
        checkShellResult(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&rawItem)), message);
        const std::unique_ptr<IShellItem, decltype(release)> item{rawItem, release};
        IQueryAssociations *rawQuery{};
        if (SUCCEEDED(item->BindToHandler(nullptr, BHID_AssociationArray, IID_PPV_ARGS(&rawQuery)))) {
            const std::unique_ptr<IQueryAssociations, decltype(release)> query{rawQuery, release};
            const auto name = associationString(*query, ASSOCSTR_FRIENDLYAPPNAME);
            if (!name.empty()) {
                associations.defaultLabel = fileDisplayName(name);
                associations.defaultIcon.png = getShellIcon(associationString(*query, ASSOCSTR_EXECUTABLE));
            }
        }
        return associations;
    }

    std::vector<TrashEntry> listTrash(bool showHiddenFiles) {
        constexpr auto message = "etabli_trash_read_failed";
        const auto apartment = initializeShell(message);
        const auto check = [message](HRESULT result) { checkShellResult(result, message); };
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
        std::vector<TrashEntry> entries;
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
            const std::shared_ptr<std::remove_pointer_t<PIDLIST_ABSOLUTE>> identifier{
                ILCombine(trash.get(), child.get()),
                freeMemory};
            if (!identifier) {
                check(E_OUTOFMEMORY);
            }
            const std::string id{reinterpret_cast<const char *>(identifier.get()), ILGetSize(identifier.get())};
            entries.push_back(
                {std::string{utf8.begin(), utf8.end()},
                 id,
                 trashDeletionDate(item.get()),
                 [identifier](TrashAction action) { applyTrashAction(identifier.get(), action); }});
        }
        return entries;
    }

    void trashFile(const std::filesystem::path &path) {
        constexpr auto message = "etabli_trash_failed";
        const auto apartment = initializeShell(message);
        IShellItem *rawItem{};
        checkShellResult(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&rawItem)), message);
        const std::unique_ptr<IShellItem, decltype(release)> item{rawItem, release};
        deleteShellItem(item.get(), FOFX_RECYCLEONDELETE | FOF_NOERRORUI | FOF_SILENT, message);
    }
}
