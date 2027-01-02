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
#include <windows.h>
#include <wtypes.h>

#include <initguid.h>
#include <propkey.h>
#include <propsys.h>
#include <shellapi.h>
#include <shobjidl.h>
#include <winver.h>

module etabli.running_applications;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.window_manager;
import etabli.window_handles;

namespace etabli {
    namespace {
        struct ApplicationWindow {
            std::wstring name;
            HWND window;
        };

        std::string utf8(const std::wstring &name);

        struct ApplicationEnumeration {
            std::map<std::wstring, ApplicationWindow> applications;
            std::exception_ptr error;
            HWND excluded;
            std::vector<ExternalApplicationWindow> *external{};
            HWND foreground{};
            bool shellWindow{};
        };

        std::wstring applicationId(HWND window) {
            IPropertyStore *store{};
            if (FAILED(SHGetPropertyStoreForWindow(window, IID_PPV_ARGS(&store)))) {
                return {};
            }
            const auto release = [](IPropertyStore *value) { value->Release(); };
            const std::unique_ptr<IPropertyStore, decltype(release)> properties{store, release};
            PROPVARIANT value{};
            const auto clear = [](PROPVARIANT *property) { PropVariantClear(property); };
            const std::unique_ptr<PROPVARIANT, decltype(clear)> property{&value, clear};
            if (SUCCEEDED(properties->GetValue(PKEY_AppUserModel_ID, &value)) && value.vt == VT_LPWSTR &&
                value.pwszVal) {
                return value.pwszVal;
            }
            return {};
        }

        std::wstring executablePath(DWORD processId) {
            const auto closeProcess = [](void *process) { CloseHandle(process); };
            const std::unique_ptr<void, decltype(closeProcess)> process{
                OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, processId),
                closeProcess};
            if (!process) {
                return {};
            }
            std::wstring path(32768, L'\0');
            auto length = static_cast<DWORD>(path.size());
            if (!QueryFullProcessImageNameW(process.get(), 0, path.data(), &length)) {
                return {};
            }
            path.resize(length);
            return path;
        }

        std::wstring shellApplicationName(const std::wstring &appId) {
            if (appId.empty()) {
                return {};
            }
            const auto path = L"shell:AppsFolder\\" + appId;
            IShellItem *item{};
            if (FAILED(SHCreateItemFromParsingName(path.c_str(), nullptr, IID_PPV_ARGS(&item)))) {
                return {};
            }
            const std::unique_ptr<IShellItem, decltype([](IShellItem *value) { value->Release(); })> application{item};
            PWSTR value{};
            const auto result = application->GetDisplayName(SIGDN_NORMALDISPLAY, &value);
            const std::unique_ptr<wchar_t, decltype(&CoTaskMemFree)> name{value, CoTaskMemFree};
            return SUCCEEDED(result) && name ? name.get() : L"";
        }

        std::wstring executableDescription(const std::wstring &executable) {
            if (executable.empty()) {
                return {};
            }
            const auto size = GetFileVersionInfoSizeW(executable.c_str(), nullptr);
            if (size == 0) {
                return {};
            }
            std::vector<std::byte> data(size);
            if (!GetFileVersionInfoW(executable.c_str(), 0, size, data.data())) {
                return {};
            }

            void *translations{};
            UINT length{};
            if (!VerQueryValueW(data.data(), L"\\VarFileInfo\\Translation", &translations, &length)) {
                return {};
            }
            const auto *languages = static_cast<const WORD *>(translations);
            for (std::size_t index = 0; index + 1 < length / sizeof(WORD); index += 2) {
                const auto query = std::format(
                    L"\\StringFileInfo\\{:04x}{:04x}\\FileDescription",
                    languages[index],
                    languages[index + 1]);
                void *description{};
                UINT characters{};
                if (VerQueryValueW(data.data(), query.c_str(), &description, &characters) && characters > 1) {
                    return {static_cast<const wchar_t *>(description), characters - 1};
                }
            }
            return {};
        }

        BOOL CALLBACK collectApplication(
            HWND window,
            LPARAM data) {
            auto &state = *reinterpret_cast<ApplicationEnumeration *>(data);
            try {
                const auto styles = GetWindowLongPtrW(window, GWL_EXSTYLE);
                const auto forced = (styles & WS_EX_APPWINDOW) != 0;
                if (window == state.excluded || !isApplicationWindow(reinterpret_cast<std::uintptr_t>(window))) {
                    return TRUE;
                }

                DWORD processId{};
                GetWindowThreadProcessId(window, &processId);
                if (state.shellWindow && processId == GetCurrentProcessId()) {
                    return TRUE;
                }
                const auto executable = executablePath(processId);
                const auto appId = applicationId(window);
                std::wstring title(GetWindowTextLengthW(window) + 1, L'\0');
                title.resize(GetWindowTextW(window, title.data(), static_cast<int>(title.size())));
                if (title.empty() && !forced) {
                    return TRUE;
                }

                if (state.external) {
                    if (processId == GetCurrentProcessId()) {
                        return TRUE;
                    }
                    WINDOWPLACEMENT placement{};
                    placement.length = sizeof(placement);
                    if (GetWindowPlacement(window, &placement)) {
                        const auto &rect = placement.rcNormalPosition;
                        state.external->push_back({
                            reinterpret_cast<std::uintptr_t>(window),
                            processId,
                            {utf8(appId), utf8(executable)},
                            utf8(title),
                            {static_cast<float>(rect.left),
                             static_cast<float>(rect.top),
                             static_cast<float>(rect.right - rect.left),
                             static_cast<float>(rect.bottom - rect.top)},
                            placement.showCmd == SW_SHOWMAXIMIZED || (placement.flags & WPF_RESTORETOMAXIMIZED) != 0,
                            [window, processId](Rect rect, bool maximize) {
                                DWORD currentProcess{};
                                GetWindowThreadProcessId(window, &currentProcess);
                                if (currentProcess != processId) {
                                    return false;
                                }
                                WINDOWPLACEMENT restored{};
                                restored.length = sizeof(restored);
                                restored.showCmd = maximize ? SW_SHOWMAXIMIZED : SW_SHOWNOACTIVATE;
                                restored.rcNormalPosition = {
                                    static_cast<LONG>(rect.x),
                                    static_cast<LONG>(rect.y),
                                    static_cast<LONG>(rect.x + rect.width),
                                    static_cast<LONG>(rect.y + rect.height)};
                                return SetWindowPlacement(window, &restored) != FALSE;
                            },
                        });
                    }
                    return TRUE;
                }

                if (state.shellWindow) {
                    auto key = executable;
                    CharLowerBuffW(key.data(), static_cast<DWORD>(key.size()));
                    if (!appId.empty()) {
                        key = L"app:" + appId;
                    } else if (!key.empty()) {
                        key = L"exe:" + key;
                    } else {
                        key = L"pid:" + std::to_wstring(processId);
                    }
                    auto [entry, inserted] = state.applications.try_emplace(std::move(key));
                    if (inserted) {
                        auto name = shellApplicationName(appId);
                        if (name.empty()) {
                            name = executableDescription(executable);
                        }
                        if (name.empty()) {
                            name = title.empty() ? std::filesystem::path{executable}.stem().native() : std::move(title);
                        }
                        entry->second = {std::move(name), window};
                    } else if (window == state.foreground) {
                        entry->second.window = window;
                    }
                } else if (!executable.empty() && appId.empty()) {
                    auto key = executable;
                    CharLowerBuffW(key.data(), static_cast<DWORD>(key.size()));
                    auto [entry, inserted] = state.applications.try_emplace(
                        L"exe:" + key,
                        ApplicationWindow{std::filesystem::path{executable}.stem().native(), window});
                    if (!inserted && window == state.foreground) {
                        entry->second.window = window;
                    }
                } else if (!appId.empty()) {
                    auto name = appId;
                    const auto separator = name.rfind(L'!');
                    if (separator != std::wstring::npos && !title.empty()) {
                        name = title;
                    } else if (!executable.empty()) {
                        name = std::filesystem::path{executable}.stem().native();
                    }
                    state.applications.try_emplace(L"app:" + appId, ApplicationWindow{std::move(name), window});
                } else if (!title.empty()) {
                    state.applications.try_emplace(
                        L"pid:" + std::to_wstring(processId),
                        ApplicationWindow{std::move(title), window});
                }
                return TRUE;
            } catch (...) {
                state.error = std::current_exception();
                return FALSE;
            }
        }

        std::string utf8(const std::wstring &name) {
            const auto size = static_cast<int>(name.size());
            const auto bytes = WideCharToMultiByte(CP_UTF8, 0, name.data(), size, nullptr, 0, nullptr, nullptr);
            std::string converted(bytes, '\0');
            if (bytes > 0) {
                WideCharToMultiByte(CP_UTF8, 0, name.data(), size, converted.data(), bytes, nullptr, nullptr);
            }
            return converted;
        }
    }

    std::optional<std::vector<ExternalApplicationWindow>> getExternalApplicationWindows(WindowHandles source) {
        std::vector<ExternalApplicationWindow> windows;
        ApplicationEnumeration state{.excluded = static_cast<HWND>(source.window), .external = &windows};
        const auto initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        const auto uninitialize = [initialized](void *) {
            if (SUCCEEDED(initialized)) {
                CoUninitialize();
            }
        };
        const std::unique_ptr<void, decltype(uninitialize)> apartment{&state, uninitialize};
        if (!EnumWindows(collectApplication, reinterpret_cast<LPARAM>(&state))) {
            return std::nullopt;
        }
        return windows;
    }

    static void CALLBACK notifyApplicationForegroundChanged(
        HWINEVENTHOOK,
        DWORD,
        HWND,
        LONG,
        LONG,
        DWORD,
        DWORD) {
        try {
            ctx().events.push(RUNNING_APPLICATION_FOREGROUND_CHANGED);
        } catch (...) {
        }
    }

    std::shared_ptr<void> watchRunningApplicationForeground(WindowHandles source) {
        const auto window = static_cast<HWND>(source.window);
        if (source.system != WindowSystem::win32 || (GetWindowLongPtrW(window, GWL_EXSTYLE) & WS_EX_APPWINDOW) == 0) {
            return {};
        }
        const auto hook = SetWinEventHook(
            EVENT_SYSTEM_FOREGROUND,
            EVENT_SYSTEM_FOREGROUND,
            nullptr,
            notifyApplicationForegroundChanged,
            0,
            0,
            WINEVENT_OUTOFCONTEXT);
        if (!hook) {
            return {};
        }
        return {hook, [](HWINEVENTHOOK handle) { UnhookWinEvent(handle); }};
    }

    std::optional<std::vector<RunningApplication>> getRunningApplications(
        WindowHandles source,
        std::string_view) {
        const auto initialized = CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
        const auto uninitialize = [initialized](void *) {
            if (SUCCEEDED(initialized)) {
                CoUninitialize();
            }
        };
        const auto sourceWindow = static_cast<HWND>(source.window);
        const auto shellWindow = (GetWindowLongPtrW(sourceWindow, GWL_EXSTYLE) & WS_EX_APPWINDOW) != 0;
        const auto foreground = GetForegroundWindow();
        HWND activeWindow{};
        if (shellWindow && foreground) {
            DWORD foregroundProcess{};
            GetWindowThreadProcessId(foreground, &foregroundProcess);
            activeWindow = foregroundProcess == GetCurrentProcessId() ? sourceWindow
                                                                      : GetAncestor(foreground, GA_ROOTOWNER);
        }
        ApplicationEnumeration state{.excluded = sourceWindow, .foreground = activeWindow, .shellWindow = shellWindow};
        const std::unique_ptr<void, decltype(uninitialize)> apartment{&state, uninitialize};
        if (!EnumWindows(collectApplication, reinterpret_cast<LPARAM>(&state))) {
            if (state.error) {
                std::rethrow_exception(state.error);
            }
            return std::nullopt;
        }
        if (shellWindow) {
            std::wstring name(GetWindowTextLengthW(sourceWindow) + 1, L'\0');
            name.resize(GetWindowTextW(sourceWindow, name.data(), static_cast<int>(name.size())));
            if (name.empty()) {
                name = L"\u00c9tabli";
            }
            state.applications.try_emplace(L"self", ApplicationWindow{std::move(name), sourceWindow});
        }
        std::vector<RunningApplication> applications;
        applications.reserve(state.applications.size());
        for (const auto &[id, target] : state.applications) {
            applications.push_back(
                {utf8(id),
                 utf8(target.name),
                 [window = target.window, managed = shellWindow && target.window != sourceWindow](std::uint32_t) {
                     const auto id = reinterpret_cast<std::uintptr_t>(window);
                     if (managed) {
                         ctx().events.push(ACTIVATE_EXTERNAL_WINDOW, id);
                     } else {
                         activateExternalWindow(id);
                     }
                 },
                 target.window == state.foreground,
                 shellWindow && target.window == sourceWindow});
        }
        std::ranges::stable_sort(applications, {}, &RunningApplication::name);
        return applications;
    }
}
