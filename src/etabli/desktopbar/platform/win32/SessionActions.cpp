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
#include <powrprof.h>
#include <wtsapi32.h>

module etabli.app.session_actions;

import std;

namespace etabli {
    namespace {
        DWORD withShutdownPrivilege(auto operation) {
            LUID privilege{};
            if (!LookupPrivilegeValueW(nullptr, L"SeShutdownPrivilege", &privilege)) {
                return GetLastError();
            }
            HANDLE token{};
            if (!OpenProcessToken(GetCurrentProcess(), TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY, &token)) {
                return GetLastError();
            }

            TOKEN_PRIVILEGES request{1, {{privilege, SE_PRIVILEGE_ENABLED}}};
            TOKEN_PRIVILEGES previous{};
            DWORD size{};
            DWORD result{};
            AdjustTokenPrivileges(token, FALSE, &request, sizeof(previous), &previous, &size);
            result = GetLastError();
            if (result == ERROR_SUCCESS) {
                result = operation();
                AdjustTokenPrivileges(token, FALSE, &previous, 0, nullptr, nullptr);
            }
            CloseHandle(token);
            return result;
        }

        DWORD actionResult(bool success) {
            if (success) {
                return ERROR_SUCCESS;
            }
            const auto error = GetLastError();
            return error == ERROR_SUCCESS ? ERROR_GEN_FAILURE : error;
        }

        std::string utf8(std::wstring_view value) {
            const auto length = static_cast<int>(value.size());
            const auto size = WideCharToMultiByte(CP_UTF8, 0, value.data(), length, nullptr, 0, nullptr, nullptr);
            std::string result(size, '\0');
            if (size > 0) {
                WideCharToMultiByte(CP_UTF8, 0, value.data(), length, result.data(), size, nullptr, nullptr);
            }
            return result;
        }

        std::string errorMessage(DWORD code) {
            std::array<wchar_t, 512> message{};
            const auto length = FormatMessageW(
                FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS | FORMAT_MESSAGE_MAX_WIDTH_MASK,
                nullptr,
                code,
                0,
                message.data(),
                static_cast<DWORD>(message.size()),
                nullptr);
            auto text = std::wstring_view{message.data(), length};
            while (!text.empty() && (text.back() == L'\r' || text.back() == L'\n' || text.back() == L' ')) {
                text.remove_suffix(1);
            }
            return text.empty() ? std::to_string(code) : utf8(text);
        }
    }

    std::vector<SessionAction> getAvailableSessionActions(SessionMode) {
        std::vector actions{SessionAction::LOGOUT};
        if (withShutdownPrivilege([] { return ERROR_SUCCESS; }) == ERROR_SUCCESS) {
            actions.push_back(SessionAction::RESTART);
            actions.push_back(SessionAction::POWER_OFF);
            SYSTEM_POWER_CAPABILITIES capabilities{};
            if (GetPwrCapabilities(&capabilities)) {
                if (capabilities.SystemS1 || capabilities.SystemS2 || capabilities.SystemS3 || capabilities.AoAc) {
                    actions.push_back(SessionAction::SUSPEND);
                }
                if (capabilities.SystemS4 && capabilities.HiberFilePresent) {
                    actions.push_back(SessionAction::HIBERNATE);
                }
            }
        }
        if (!GetSystemMetrics(SM_REMOTESESSION)) {
            actions.push_back(SessionAction::SWITCH_USER);
        }
        return actions;
    }

    std::string getSessionUserName() {
        std::array<wchar_t, 257> name{};
        auto length = static_cast<DWORD>(name.size());
        return GetUserNameW(name.data(), &length) ? utf8({name.data(), length - 1}) : std::string{};
    }

    std::optional<std::string> performSessionAction(
        SessionAction action,
        SessionMode) {
        constexpr DWORD reason = SHTDN_REASON_MAJOR_OTHER | SHTDN_REASON_MINOR_OTHER | SHTDN_REASON_FLAG_PLANNED;
        DWORD result{};
        switch (action) {
        case SessionAction::LOGOUT:
            result = actionResult(ExitWindowsEx(EWX_LOGOFF, reason));
            break;
        case SessionAction::RESTART:
        case SessionAction::POWER_OFF:
            result = withShutdownPrivilege([action, reason] {
                return actionResult(
                    ExitWindowsEx(action == SessionAction::RESTART ? EWX_REBOOT : EWX_POWEROFF, reason));
            });
            break;
        case SessionAction::SUSPEND:
        case SessionAction::HIBERNATE:
            result = withShutdownPrivilege(
                [action] { return actionResult(SetSuspendState(action == SessionAction::HIBERNATE, FALSE, FALSE)); });
            break;
        case SessionAction::LOCK:
        case SessionAction::HYBRID_SLEEP:
            result = ERROR_NOT_SUPPORTED;
            break;
        case SessionAction::SWITCH_USER:
            result = actionResult(WTSDisconnectSession(WTS_CURRENT_SERVER_HANDLE, WTS_CURRENT_SESSION, FALSE));
            break;
        }
        return result == ERROR_SUCCESS ? std::nullopt : std::optional{errorMessage(result)};
    }
}
