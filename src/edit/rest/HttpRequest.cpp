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

module etabli.edit.rest.request;

import std;
import etabli.json;

namespace etabli::edit {
    namespace {
        std::string_view trim(std::string_view text) {
            const auto first = text.find_first_not_of(" \t\r\n");
            if (first == std::string_view::npos) {
                return {};
            }
            return text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
        }

        std::string resolve(
            std::string_view text,
            const HttpVariables &variables,
            const HttpVariables &localVariables,
            const HttpVariables &responses,
            const bool jsonBody,
            const unsigned depth = 0) {
            if (depth == 32) {
                throw std::runtime_error{"Circular or deeply nested HTTP variables"};
            }
            std::string result;
            while (!text.empty()) {
                const auto start = text.find("{{");
                result += text.substr(0, start);
                if (start == std::string_view::npos) {
                    break;
                }
                const auto end = text.find("}}", start + 2);
                if (end == std::string_view::npos) {
                    throw std::runtime_error{"Unclosed HTTP variable"};
                }
                const std::string key{trim(text.substr(start + 2, end - start - 2))};
                constexpr std::string_view marker{".response.body.$"};
                const auto reference = key.find(marker);
                std::string value;
                if (const auto variable = variables.find(key); variable != variables.end()) {
                    value = resolve(variable->second, variables, localVariables, responses, false, depth + 1);
                } else if (const auto local = localVariables.find(key); local != localVariables.end()) {
                    value = local->second;
                } else if (reference != std::string::npos) {
                    const auto response = responses.find(key.substr(0, reference));
                    if (response == responses.end()) {
                        throw std::runtime_error{"Missing successful response for " + key.substr(0, reference)};
                    }
                    const auto document = JsonDocument::tryParse(response->second);
                    if (!document) {
                        throw std::runtime_error{"Referenced response is not JSON"};
                    }
                    auto field = document->getRoot();
                    auto path = std::string_view{key}.substr(reference + marker.size());
                    while (!path.empty() && field.isValid()) {
                        if (path.front() == '.') {
                            path.remove_prefix(1);
                            const auto endKey = path.find_first_of(".[");
                            field = field[std::string{path.substr(0, endKey)}];
                            path.remove_prefix(std::min(path.size(), endKey));
                        } else if (path.front() == '[') {
                            path.remove_prefix(1);
                            std::size_t index{};
                            const auto parsed = std::from_chars(path.data(), path.data() + path.size(), index);
                            if (parsed.ec != std::errc{} || parsed.ptr == path.data() + path.size() ||
                                *parsed.ptr != ']') {
                                throw std::runtime_error{"Invalid JSON response index"};
                            }
                            field = field[index];
                            path.remove_prefix(parsed.ptr - path.data() + 1);
                        } else {
                            throw std::runtime_error{"Invalid JSON response path"};
                        }
                    }
                    if (!field.isValid()) {
                        throw std::runtime_error{"Missing JSON response field " + key};
                    }
                    if (field.isString()) {
                        value = field.getString();
                    } else {
                        if (field.isObject() || field.isArray()) {
                            throw std::runtime_error{"Expected a scalar JSON response field"};
                        }
                        if (field.isNull()) {
                            value = "null";
                        } else if (field.isBoolean()) {
                            value = field.getBoolean() ? "true" : "false";
                        } else {
                            value = std::format("{}", field.getDouble());
                        }
                    }
                } else {
                    throw std::runtime_error{"Missing HTTP variable " + key};
                }
                if (jsonBody) {
                    bool quoted{};
                    bool escaped{};
                    for (const auto character : result) {
                        if (escaped) {
                            escaped = false;
                        } else if (character == '\\' && quoted) {
                            escaped = true;
                        } else if (character == '"') {
                            quoted = !quoted;
                        }
                    }
                    if (quoted) {
                        JsonDocument encoded;
                        encoded.getRoot().set("value", value);
                        const auto json = encoded.dump(-1);
                        value = json.substr(json.find(':') + 2);
                        value.resize(value.size() - 2);
                    }
                }
                result += value;
                text.remove_prefix(end + 2);
            }
            return result;
        }
    }

    HttpDocument parseHttpDocument(const std::string_view text) {
        HttpDocument document;
        HttpRequest request;
        request.firstLine = 1;
        bool inBody{};
        const auto append = [&] {
            if (!request.method.empty()) {
                document.requests.push_back(std::move(request));
                return;
            }
            if (!request.name.empty()) {
                throw std::runtime_error{"Missing HTTP request after # @name"};
            }
        };

        std::istringstream input{std::string{text}};
        std::string raw;
        for (std::size_t line = 1; std::getline(input, raw); ++line) {
            if (raw.ends_with('\r')) {
                raw.pop_back();
            }
            const auto value = trim(raw);
            if (raw == "###" || raw.starts_with("### ")) {
                append();
                request = {};
                request.firstLine = line + 1;
                inBody = false;
            } else if (request.method.empty()) {
                if (value.starts_with("# @name ")) {
                    request.name = trim(value.substr(8));
                } else if (value.starts_with('@')) {
                    const auto equals = value.find('=');
                    if (equals == std::string_view::npos || trim(value.substr(1, equals - 1)).empty()) {
                        throw std::runtime_error{std::format("Invalid HTTP variable on line {}", line)};
                    }
                    document.variables[std::string{trim(value.substr(1, equals - 1))}] = trim(value.substr(equals + 1));
                } else if (!value.empty() && !value.starts_with('#') && !value.starts_with("//")) {
                    const auto space = value.find_first_of(" \t");
                    if (space == std::string_view::npos || trim(value.substr(space + 1)).empty()) {
                        throw std::runtime_error{std::format("Expected METHOD URL on line {}", line)};
                    }
                    request.method = value.substr(0, space);
                    request.url = trim(value.substr(space + 1));
                    request.line = line;
                }
            } else if (inBody) {
                request.body += raw;
                request.body += '\n';
            } else if (value.empty()) {
                inBody = true;
            } else {
                request.headers.emplace_back(value);
            }
        }
        append();
        std::set<std::string> names;
        for (const auto &entry : document.requests) {
            if (!entry.name.empty() && !names.insert(entry.name).second) {
                throw std::runtime_error{"Duplicate HTTP request name " + entry.name};
            }
        }
        if (document.requests.empty()) {
            throw std::runtime_error{"The file contains no HTTP requests"};
        }
        return document;
    }

    HttpRequest resolveHttpRequest(
        HttpRequest request,
        const HttpVariables &variables,
        const HttpVariables &localVariables,
        const HttpVariables &responses) {
        constexpr std::array methods{"GET", "HEAD", "POST", "PUT", "PATCH", "DELETE", "OPTIONS"};
        if (std::ranges::find(methods, request.method) == methods.end()) {
            throw std::runtime_error{"Unsupported HTTP method"};
        }
        request.url = resolve(request.url, variables, localVariables, responses, false);
        if ((!request.url.starts_with("http://") && !request.url.starts_with("https://")) ||
            request.url.find_first_of(" \t\r\n") != std::string::npos || request.url.contains('\0')) {
            throw std::runtime_error{"Expected an HTTP or HTTPS URL"};
        }
        bool contentType{};
        for (auto &header : request.headers) {
            header = resolve(header, variables, localVariables, responses, false);
            const auto colon = header.find(':');
            if (colon == std::string::npos || colon == 0 || header.find_first_of("\r\n") != std::string::npos ||
                header.contains('\0')) {
                throw std::runtime_error{"Invalid HTTP header"};
            }
            auto name = header.substr(0, colon);
            std::ranges::transform(name, name.begin(), [](const char c) {
                return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c;
            });
            contentType |= name == "content-type";
        }
        request.body = resolve(trim(request.body), variables, localVariables, responses, true);
        if (!request.body.empty()) {
            if (!JsonDocument::tryParse(request.body)) {
                throw std::runtime_error{"Invalid JSON request body"};
            }
            if (request.method == "HEAD") {
                throw std::runtime_error{"HEAD cannot include a request body"};
            }
            if (!contentType) {
                request.headers.emplace_back("Content-Type: application/json");
            }
        }
        return request;
    }
}
