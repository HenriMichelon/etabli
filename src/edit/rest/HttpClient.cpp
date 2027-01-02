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

#include <curl/curl.h>

module etabli.edit.rest.client;

import std;
import etabli.edit.rest.request;

namespace etabli::edit {
    namespace {
        struct ReceiveBuffer {
            std::string &text;
            std::size_t limit;
        };

        std::size_t receive(
            char *bytes,
            std::size_t size,
            std::size_t count,
            void *target) noexcept {
            auto &buffer = *static_cast<ReceiveBuffer *>(target);
            if (size != 0 && count > (buffer.limit - buffer.text.size()) / size) {
                return 0;
            }
            const auto length = size * count;
            try {
                buffer.text.append(bytes, length);
                return length;
            } catch (...) {
                return 0;
            }
        }

        int cancelTransfer(
            void *target,
            curl_off_t,
            curl_off_t,
            curl_off_t,
            curl_off_t) noexcept {
            return static_cast<const std::stop_token *>(target)->stop_requested() ? 1 : 0;
        }
    }

    HttpResponse sendHttpRequest(
        const HttpRequest &request,
        std::stop_token stop) {
        HttpResponse response;
        if (stop.stop_requested()) {
            response.error = "Request cancelled";
            return response;
        }
        static const auto initialized = curl_global_init(CURL_GLOBAL_DEFAULT);
        if (initialized != CURLE_OK) {
            response.error = curl_easy_strerror(initialized);
            return response;
        }
        const std::unique_ptr<CURL, decltype(&curl_easy_cleanup)> handle{curl_easy_init(), curl_easy_cleanup};
        if (!handle) {
            response.error = "Could not initialize HTTP request";
            return response;
        }
        std::unique_ptr<curl_slist, decltype(&curl_slist_free_all)> headers{nullptr, curl_slist_free_all};
        for (const auto &header : request.headers) {
            auto *updated = curl_slist_append(headers.get(), header.c_str());
            if (!updated) {
                response.error = "Could not allocate HTTP headers";
                return response;
            }
            headers.release();
            headers.reset(updated);
        }
        ReceiveBuffer responseHeaders{response.headers, 256 * 1024};
        ReceiveBuffer responseBody{response.body, 8 * 1024 * 1024};
        curl_easy_setopt(handle.get(), CURLOPT_URL, request.url.c_str());
        curl_easy_setopt(handle.get(), CURLOPT_PROTOCOLS_STR, "http,https");
        curl_easy_setopt(handle.get(), CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(handle.get(), CURLOPT_CONNECTTIMEOUT, 10L);
        curl_easy_setopt(handle.get(), CURLOPT_TIMEOUT, 30L);
        curl_easy_setopt(handle.get(), CURLOPT_HTTPHEADER, headers.get());
        curl_easy_setopt(handle.get(), CURLOPT_CUSTOMREQUEST, request.method.c_str());
        if (request.method == "HEAD") {
            curl_easy_setopt(handle.get(), CURLOPT_NOBODY, 1L);
        } else if (!request.body.empty() || request.method == "POST") {
            curl_easy_setopt(handle.get(), CURLOPT_POSTFIELDS, request.body.data());
            curl_easy_setopt(handle.get(), CURLOPT_POSTFIELDSIZE_LARGE, static_cast<curl_off_t>(request.body.size()));
        }
        curl_easy_setopt(handle.get(), CURLOPT_HEADERFUNCTION, receive);
        curl_easy_setopt(handle.get(), CURLOPT_HEADERDATA, &responseHeaders);
        curl_easy_setopt(handle.get(), CURLOPT_WRITEFUNCTION, receive);
        curl_easy_setopt(handle.get(), CURLOPT_WRITEDATA, &responseBody);
        curl_easy_setopt(handle.get(), CURLOPT_NOPROGRESS, 0L);
        curl_easy_setopt(handle.get(), CURLOPT_XFERINFOFUNCTION, cancelTransfer);
        curl_easy_setopt(handle.get(), CURLOPT_XFERINFODATA, &stop);

        const auto start = std::chrono::steady_clock::now();
        const auto result = curl_easy_perform(handle.get());
        response.duration = std::chrono::duration_cast<std::chrono::milliseconds>(
            std::chrono::steady_clock::now() - start);
        curl_easy_getinfo(handle.get(), CURLINFO_RESPONSE_CODE, &response.status);
        if (result != CURLE_OK) {
            response.error = stop.stop_requested() ? "Request cancelled" : curl_easy_strerror(result);
        }
        return response;
    }
}
