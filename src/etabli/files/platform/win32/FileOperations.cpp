module;
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <png.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <shlwapi.h>
#include <windows.h>

module etabli.app.file_operations;

import std;
import etabli.locale;

namespace etabli {
    namespace {
        constexpr auto release = [](auto *object) { object->Release(); };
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

        std::vector<char> applicationIcon(const std::wstring &executable) {
            if (executable.empty()) {
                return {};
            }
            IShellItemImageFactory *rawFactory{};
            if (FAILED(SHCreateItemFromParsingName(executable.c_str(), nullptr, IID_PPV_ARGS(&rawFactory)))) {
                return {};
            }
            const std::unique_ptr<IShellItemImageFactory, decltype(release)> factory{rawFactory, release};
            HBITMAP rawBitmap{};
            if (FAILED(factory->GetImage({48, 48}, SIIGBF_ICONONLY, &rawBitmap))) {
                return {};
            }
            const auto deleteBitmap = [](HBITMAP bitmap) { DeleteObject(bitmap); };
            const std::unique_ptr<std::remove_pointer_t<HBITMAP>, decltype(deleteBitmap)> bitmap{
                rawBitmap,
                deleteBitmap};
            BITMAP details{};
            if (!GetObjectW(bitmap.get(), sizeof(details), &details) || details.bmWidth <= 0 || details.bmHeight <= 0) {
                return {};
            }
            BITMAPINFO info{};
            info.bmiHeader.biSize = sizeof(info.bmiHeader);
            info.bmiHeader.biWidth = details.bmWidth;
            info.bmiHeader.biHeight = -details.bmHeight;
            info.bmiHeader.biPlanes = 1;
            info.bmiHeader.biBitCount = 32;
            info.bmiHeader.biCompression = BI_RGB;
            const auto deleteContext = [](HDC context) { DeleteDC(context); };
            const std::unique_ptr<std::remove_pointer_t<HDC>, decltype(deleteContext)> context{
                CreateCompatibleDC(nullptr),
                deleteContext};
            const auto height = static_cast<UINT>(details.bmHeight);
            std::vector<unsigned char> pixels(static_cast<std::size_t>(details.bmWidth) * height * 4);
            if (!context || GetDIBits(context.get(), bitmap.get(), 0, height, pixels.data(), &info, DIB_RGB_COLORS) !=
                                static_cast<int>(height)) {
                return {};
            }

            bool hasAlpha{};
            for (std::size_t pixel = 0; pixel < pixels.size(); pixel += 4) {
                const auto alpha = static_cast<unsigned>(pixels[pixel + 3]);
                if (alpha == 0) {
                    continue;
                }
                hasAlpha = true;
                for (std::size_t component = 0; component < 3; ++component) {
                    auto &channel = pixels[pixel + component];
                    channel = static_cast<unsigned char>(std::min(255u, (channel * 255u + alpha / 2) / alpha));
                }
            }
            if (!hasAlpha) {
                return {};
            }

            png_image image{};
            image.version = PNG_IMAGE_VERSION;
            image.width = static_cast<png_uint_32>(details.bmWidth);
            image.height = height;
            image.format = PNG_FORMAT_BGRA;
            png_alloc_size_t size{};
            if (!png_image_write_to_memory(&image, nullptr, &size, 0, pixels.data(), 0, nullptr)) {
                return {};
            }
            std::vector<char> encoded(size);
            if (!png_image_write_to_memory(&image, encoded.data(), &size, 0, pixels.data(), 0, nullptr)) {
                return {};
            }
            encoded.resize(size);
            return encoded;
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
            const auto uninitialize = [](const char *) { CoUninitialize(); };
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

    void openFile(const std::filesystem::path &path) {
        const auto result = ShellExecuteW(nullptr, L"open", path.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
        if (reinterpret_cast<std::intptr_t>(result) <= 32) {
            throw std::runtime_error{_T("etabli_launch_failed")};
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
                associations.defaultIcon.png = applicationIcon(associationString(*query, ASSOCSTR_EXECUTABLE));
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
