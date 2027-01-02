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

export module etabli.edit.rest.sequence;

import std;
import etabli.edit.rest.client;
import etabli.edit.rest.request;

export namespace etabli::edit {
    struct HttpStepResult {
        std::size_t line{};
        std::string method;
        std::string url;
        HttpResponse response;
        bool sent{};
    };

    struct HttpRunResult {
        std::vector<HttpStepResult> steps;
        HttpVariables responses;
        std::string error;
    };

    HttpRunResult runHttpSequence(
        std::string_view text,
        std::optional<std::size_t> line,
        const HttpVariables &localVariables,
        HttpVariables responses,
        std::stop_token stop);
}
