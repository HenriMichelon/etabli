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

module etabli.edit.projects.cmake.debug.debugger;

import std;
import etabli.edit.sources.debug_types;

namespace etabli::edit {

    std::vector<DebugVariable> Debugger::parseVariables(
        const std::string &output,
        const std::function<std::optional<DebugVariable>(const std::string &)> &parseLine) {
        auto result = std::vector<DebugVariable>{};
        auto current = std::optional<DebugVariable>{};
        const auto flush = [&] {
            if (current.has_value()) {
                auto variable = parseVariable(current->name, current->value);
                setVariableExpansions(variable, variable.name);
                result.push_back(std::move(variable));
                current.reset();
            }
        };

        const auto first = output.find_first_not_of(" \t\r\n");
        auto stream = std::istringstream{first == std::string::npos ? std::string{} : output.substr(first)};
        for (auto line = std::string{}; std::getline(stream, line);) {
            if (!line.empty() && (line.back() == '\r')) {
                line.pop_back();
            }
            if (auto variable = parseLine(line)) {
                flush();
                current = std::move(variable);
            } else if (current.has_value() && !line.empty()) {
                current->value += "\n" + line;
            }
        }
        flush();
        return result;
    }

    std::string Debugger::evaluationValue(
        const std::string &expression,
        const std::string &output) const {
        const auto marker = output.rfind(" = ");
        if (marker == std::string::npos) {
            return {};
        }
        auto value = output.substr(marker + 3);
        if (const auto end = value.find_first_of("\r\n"); end != std::string::npos) {
            value.resize(end);
        }
        return expression + " = " + value;
    }

    namespace variable_detail {
        std::string trimVariableText(const std::string &text) {
            const auto first = text.find_first_not_of(" \t\r\n");
            return first == std::string::npos ? std::string{}
                                              : text.substr(first, text.find_last_not_of(" \t\r\n") - first + 1);
        }

        struct ValueNesting {
            char quote{0};
            bool escaped{false};
            int braces{0}, brackets{0}, parentheses{0}, angles{0};

            bool top() const { return !quote && !braces && !brackets && !parentheses && !angles; }

            void consume(const char value) {
                if (quote) {
                    if (escaped) {
                        escaped = false;
                    } else if (value == '\\') {
                        escaped = true;
                    } else if (value == quote) {
                        quote = 0;
                    }
                    return;
                }
                switch (value) {
                case '"':
                case '\'':
                    quote = value;
                    break;
                case '{':
                    ++braces;
                    break;
                case '}':
                    --braces;
                    break;
                case '[':
                    ++brackets;
                    break;
                case ']':
                    --brackets;
                    break;
                case '(':
                    ++parentheses;
                    break;
                case ')':
                    --parentheses;
                    break;
                case '<':
                    ++angles;
                    break;
                case '>':
                    if (angles > 0) {
                        --angles;
                    }
                    break;
                default:
                    break;
                }
            }
        };

        DebugVariable parseVariable(
            const std::string &name,
            const std::string &value,
            const int depth) {
            auto result = DebugVariable{.name = name, .value = trimVariableText(value)};
            if (depth >= 64) {
                return result;
            }
            auto nesting = ValueNesting{};
            auto open = std::string::npos;
            auto close = std::string::npos;
            auto parenthesized = false;
            const auto first = value.find_first_not_of(" \t\r\n");
            for (auto i = std::size_t{0}; i < value.size(); ++i) {
                if (!nesting.quote && (open == std::string::npos) &&
                    ((value[i] == '{') || ((i == first) && (value[i] == '(')))) {
                    open = i;
                    parenthesized = value[i] == '(';
                }
                nesting.consume(value[i]);
                if ((open != std::string::npos) && !nesting.quote &&
                    (parenthesized ? nesting.parentheses == 0 : nesting.braces == 0)) {
                    close = i;
                    break;
                }
            }
            if ((open == std::string::npos) || (close == std::string::npos)) {
                return result;
            }
            const auto body = value.substr(open + 1, close - open - 1);
            auto start = std::size_t{0};
            nesting = {};
            auto namedChildren = false;
            const auto addChild = [&](const std::string &raw) {
                const auto text = trimVariableText(raw);
                if (text.empty()) {
                    return;
                }
                auto childNesting = ValueNesting{};
                auto equal = std::string::npos;
                for (auto i = std::size_t{0}; i < text.size(); ++i) {
                    if (childNesting.top() && (text[i] == '=')) {
                        equal = i;
                        break;
                    }
                    childNesting.consume(text[i]);
                }
                auto childName = equal == std::string::npos ? std::format("[{}]", result.children.size())
                                                            : trimVariableText(text.substr(0, equal));
                namedChildren = namedChildren || (equal != std::string::npos);

                if (!childName.empty() && (childName.front() == '(')) {
                    auto typeNesting = ValueNesting{};
                    for (auto i = std::size_t{0}; i < childName.size(); ++i) {
                        typeNesting.consume(childName[i]);
                        if (typeNesting.top()) {
                            childName = trimVariableText(childName.substr(i + 1));
                            break;
                        }
                    }
                }
                result.children.push_back(
                    parseVariable(childName, equal == std::string::npos ? text : text.substr(equal + 1), depth + 1));
            };
            for (auto i = std::size_t{0}; i < body.size(); ++i) {
                if (nesting.top() && ((body[i] == ',') || (body[i] == '\n'))) {
                    addChild(body.substr(start, i - start));
                    start = i + 1;
                } else {
                    nesting.consume(body[i]);
                }
            }
            addChild(body.substr(start));

            if (parenthesized && !namedChildren) {
                result.children.clear();
            }
            return result;
        }
    }

    using namespace variable_detail;

    DebugVariable Debugger::parseVariable(
        const std::string &name,
        const std::string &value) {
        return variable_detail::parseVariable(name, value, 0);
    }

    std::vector<DebugThread> Debugger::threads(const std::string &output) {
        static const auto row = std::regex{R"(^\s*(\*)?\s*(?:thread #)?([0-9]+(?:\.[0-9]+)?)(?:\s+|[:,])(.*)$)"};
        auto result = std::vector<DebugThread>{};
        auto stream = std::istringstream{output};
        for (auto line = std::string{}; std::getline(stream, line);) {
            auto match = std::smatch{};
            if (std::regex_match(line, match, row)) {
                result.push_back({match[2].str(), trimVariableText(match[3].str()), match[1].matched});
            }
        }
        return result;
    }

    void Debugger::setVariableExpansions(
        DebugVariable &variable,
        const std::string &expression) {
        static const auto address = std::regex{R"(^(?:\([^)]*\)\s*)?0x([0-9a-fA-F]+)(?:\s|$))"};
        auto match = std::smatch{};
        variable.expansion.reset();
        if (variable.children.empty() && std::regex_search(variable.value, match, address) &&
            match[1].str().find_first_not_of('0') != std::string::npos) {
            variable.expansion = expression;
        }
        for (auto &child : variable.children) {
            const auto separator = expression.empty() || child.name.starts_with("[") ? "" : ".";
            setVariableExpansions(child, expression + separator + child.name);
        }
    }

}
