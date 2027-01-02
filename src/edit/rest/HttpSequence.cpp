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

module etabli.edit.rest.sequence;

import std;
import etabli.edit.rest.client;
import etabli.edit.rest.request;

namespace etabli::edit {
    namespace {
        std::string historyUrl(std::string_view url) {
            url = url.substr(0, url.find_first_of("?#"));
            const auto protocol = url.find("://");
            if (protocol == std::string_view::npos) {
                return std::string{url};
            }
            const auto start = protocol + 3;
            const auto end = url.find('/', start);
            const auto userInfo = url.substr(start, end - start).rfind('@');
            if (userInfo != std::string_view::npos) {
                return std::string{url.substr(0, start)} + std::string{url.substr(start + userInfo + 1)};
            }
            return std::string{url};
        }
    }

    HttpRunResult runHttpSequence(
        const std::string_view text,
        const std::optional<std::size_t> line,
        const HttpVariables &localVariables,
        HttpVariables responses,
        const std::stop_token stop) {
        HttpRunResult result;
        if (line) {
            result.responses = std::move(responses);
        }

        try {
            auto document = parseHttpDocument(text);
            auto requests = std::span{document.requests};
            if (line) {
                const auto next = std::ranges::upper_bound(requests, *line, {}, &HttpRequest::firstLine);
                const auto selected = next == requests.begin() ? next : std::prev(next);
                requests = std::span{selected, std::size_t{1}};
            }
            for (const auto &request : requests) {
                if (stop.stop_requested()) {
                    result.error = "Request cancelled";
                    break;
                }
                auto &step = result.steps.emplace_back(
                    HttpStepResult{request.line, request.method, historyUrl(request.url), {}, false});
                try {
                    const auto resolved = resolveHttpRequest(
                        request,
                        document.variables,
                        localVariables,
                        result.responses);
                    step.response = sendHttpRequest(resolved, stop);
                    step.sent = true;
                } catch (const std::exception &error) {
                    step.response.error = error.what();
                }
                if (!step.response.error.empty() || step.response.status < 200 || step.response.status >= 300) {
                    if (!request.name.empty()) {
                        result.responses.erase(request.name);
                    }
                    break;
                }
                if (!request.name.empty()) {
                    result.responses.insert_or_assign(request.name, step.response.body);
                }
            }
        } catch (const std::exception &error) {
            result.error = error.what();
        }
        return result;
    }
}
