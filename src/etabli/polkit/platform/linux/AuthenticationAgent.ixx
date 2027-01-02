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

export module etabli.app.authentication_agent;

import std;

export namespace etabli {
    struct AuthenticationRequest {
        enum class Stage { CHOOSE, WAITING, PROMPT, FAILED };

        unsigned long id{};
        unsigned long revision{};
        std::string message;
        std::vector<std::string> identities;
        std::string prompt;
        std::string status;
        Stage stage{Stage::CHOOSE};
        bool echo{};
    };

    class AuthenticationAgent {
    public:
        AuthenticationAgent();
        ~AuthenticationAgent();

        void poll();
        const AuthenticationRequest *getRequest() const;
        void selectIdentity(
            unsigned long id,
            std::size_t index);
        void respond(
            unsigned long id,
            unsigned long revision,
            const char *response);
        void cancel(unsigned long id);

    private:
        struct Impl;
        std::unique_ptr<Impl> impl;
    };
}
