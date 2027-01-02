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

#include <errno.h>
#include <pwd.h>
#include <security/pam_appl.h>
#include <string.h>
#include <sys/eventfd.h>
#include <unistd.h>

export module etabli.lock.authentication;

import std;

export namespace etabli {
    class Authentication {
    private:
        std::string user;
        int completion = -1;
        std::array<char, 512> secret{};
        std::thread worker;

        static int converse(
            int count,
            const pam_message **messages,
            pam_response **responses,
            void *data) {
            if (count < 1 || count > PAM_MAX_NUM_MSG) {
                return PAM_CONV_ERR;
            }
            auto *reply = static_cast<pam_response *>(
                std::calloc(static_cast<std::size_t>(count), sizeof(pam_response)));
            if (!reply) {
                return PAM_BUF_ERR;
            }
            bool supplied = false;
            for (int index = 0; index < count; ++index) {
                const int style = messages[index]->msg_style;
                if (style == PAM_TEXT_INFO || style == PAM_ERROR_MSG) {
                    continue;
                }
                if (style == PAM_PROMPT_ECHO_OFF && !supplied) {
                    reply[index].resp = strdup(static_cast<const char *>(data));
                    if (reply[index].resp) {
                        supplied = true;
                        continue;
                    }
                }
                for (int previous = 0; previous < index; ++previous) {
                    if (reply[previous].resp) {
                        explicit_bzero(reply[previous].resp, strlen(reply[previous].resp));
                        std::free(reply[previous].resp);
                    }
                }
                std::free(reply);
                return PAM_CONV_ERR;
            }
            *responses = reply;
            return PAM_SUCCESS;
        }

        bool verify() {
            const pam_conv conversation{converse, secret.data()};
            pam_handle_t *handle = nullptr;
            int result = pam_start("login", user.c_str(), &conversation, &handle);
            if (result != PAM_SUCCESS) {
                return false;
            }
            result = pam_authenticate(handle, PAM_DISALLOW_NULL_AUTHTOK);
            if (result == PAM_SUCCESS) {
                const void *authenticatedUser = nullptr;
                result = pam_get_item(handle, PAM_USER, &authenticatedUser);
                if (result == PAM_SUCCESS &&
                    (!authenticatedUser || user != static_cast<const char *>(authenticatedUser))) {
                    result = PAM_USER_UNKNOWN;
                }
            }
            if (result == PAM_SUCCESS) {
                result = pam_acct_mgmt(handle, PAM_DISALLOW_NULL_AUTHTOK);
            }
            pam_end(handle, result);
            return result == PAM_SUCCESS;
        }

    public:
        Authentication() {
            const auto *account = getpwuid(getuid());
            if (account && account->pw_name && *account->pw_name && getuid() == geteuid()) {
                user = account->pw_name;
                completion = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
            }
        }

        ~Authentication() {
            if (worker.joinable()) {
                worker.join();
            }
            explicit_bzero(secret.data(), secret.size());
            if (completion >= 0) {
                close(completion);
            }
        }

        int descriptor() const { return completion; }

        bool start(std::string_view password) {
            if (completion < 0 || worker.joinable() || password.empty() || password.size() >= secret.size()) {
                return false;
            }
            std::memcpy(secret.data(), password.data(), password.size());
            try {
                worker = std::thread([this] {
                    const std::uint64_t result = verify() ? 2 : 1;
                    explicit_bzero(secret.data(), secret.size());
                    while (write(completion, &result, sizeof(result)) < 0 && errno == EINTR) {
                    }
                });
            } catch (const std::system_error &) {
                explicit_bzero(secret.data(), secret.size());
                return false;
            }
            return true;
        }

        bool finish() {
            std::uint64_t result = 0;
            ssize_t count;
            do {
                count = read(completion, &result, sizeof(result));
            } while (count < 0 && errno == EINTR);
            if (worker.joinable()) {
                worker.join();
            }
            return count == static_cast<ssize_t>(sizeof(result)) && result == 2;
        }
    };
}
