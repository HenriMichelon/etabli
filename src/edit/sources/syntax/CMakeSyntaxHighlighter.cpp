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

module etabli.edit.sources.syntax_cmake;

import etabli.utils;

namespace etabli::edit {

    namespace {

        bool isSpace(const char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }

        bool isDigit(const char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }

        bool isWordStart(const char c) { return (c == '_') || (std::isalpha(static_cast<unsigned char>(c)) != 0); }

        bool isWordChar(const char c) { return (c == '_') || (std::isalnum(static_cast<unsigned char>(c)) != 0); }

        bool isUpperCase(const std::string_view word) {
            auto letters = false;
            for (const auto c : word) {
                if (std::islower(static_cast<unsigned char>(c)) != 0) {
                    return false;
                }
                if (std::isalpha(static_cast<unsigned char>(c)) != 0) {
                    letters = true;
                }
            }
            return letters;
        }

    }

    CMakeSyntaxHighlighter::CMakeSyntaxHighlighter()
        : keywords{"block",
                   "break",
                   "continue",
                   "else",
                   "elseif",
                   "endblock",
                   "endforeach",
                   "endfunction",
                   "endif",
                   "endmacro",
                   "endwhile",
                   "foreach",
                   "function",
                   "if",
                   "macro",
                   "return",
                   "while"},
          commands{"add_compile_definitions",
                   "add_compile_options",
                   "add_custom_command",
                   "add_custom_target",
                   "add_definitions",
                   "add_dependencies",
                   "add_executable",
                   "add_library",
                   "add_link_options",
                   "add_subdirectory",
                   "add_test",
                   "aux_source_directory",
                   "build_command",
                   "cmake_language",
                   "cmake_minimum_required",
                   "cmake_parse_arguments",
                   "cmake_path",
                   "cmake_policy",
                   "configure_file",
                   "create_test_sourcelist",
                   "define_property",
                   "enable_language",
                   "enable_testing",
                   "execute_process",
                   "export",
                   "file",
                   "find_file",
                   "find_library",
                   "find_package",
                   "find_path",
                   "find_program",
                   "fltk_wrap_ui",
                   "get_cmake_property",
                   "get_directory_property",
                   "get_filename_component",
                   "get_property",
                   "get_source_file_property",
                   "get_target_property",
                   "get_test_property",
                   "include",
                   "include_directories",
                   "include_external_msproject",
                   "include_guard",
                   "include_regular_expression",
                   "install",
                   "link_directories",
                   "link_libraries",
                   "list",
                   "load_cache",
                   "mark_as_advanced",
                   "math",
                   "message",
                   "option",
                   "project",
                   "remove_definitions",
                   "separate_arguments",
                   "set",
                   "set_directory_properties",
                   "set_property",
                   "set_source_files_properties",
                   "set_target_properties",
                   "set_tests_properties",
                   "site_name",
                   "source_group",
                   "string",
                   "target_compile_definitions",
                   "target_compile_features",
                   "target_compile_options",
                   "target_include_directories",
                   "target_link_directories",
                   "target_link_libraries",
                   "target_link_options",
                   "target_precompile_headers",
                   "target_sources",
                   "try_compile",
                   "try_run",
                   "unset",
                   "variable_watch"},
          conditions{"AND",
                     "COMMAND",
                     "DEFINED",
                     "EQUAL",
                     "EXISTS",
                     "GREATER",
                     "GREATER_EQUAL",
                     "IN",
                     "IN_LIST",
                     "IS_ABSOLUTE",
                     "IS_DIRECTORY",
                     "IS_NEWER_THAN",
                     "IS_SYMLINK",
                     "ITEMS",
                     "LESS",
                     "LESS_EQUAL",
                     "LISTS",
                     "MATCHES",
                     "NOT",
                     "OR",
                     "POLICY",
                     "RANGE",
                     "STREQUAL",
                     "STRGREATER",
                     "STRGREATER_EQUAL",
                     "STRLESS",
                     "STRLESS_EQUAL",
                     "TARGET",
                     "TEST",
                     "VERSION_EQUAL",
                     "VERSION_GREATER",
                     "VERSION_GREATER_EQUAL",
                     "VERSION_LESS",
                     "VERSION_LESS_EQUAL",
                     "ZIP_LISTS"},
          constants{"FALSE",
                    "IGNORE",
                    "N",
                    "NO",
                    "NOTFOUND",
                    "OFF",
                    "ON",
                    "TRUE",
                    "Y",
                    "YES"} {}

    int CMakeSyntaxHighlighter::bracketOpenAt(const std::string &line,
                                              const std::size_t index) {
        if ((index >= line.size()) || (line[index] != '[')) {
            return -1;
        }
        auto end = index + 1;
        while ((end < line.size()) && (line[end] == '=')) {
            end++;
        }
        if ((end >= line.size()) || (line[end] != '[')) {
            return -1;
        }
        return static_cast<int>(end - index - 1);
    }

    std::size_t CMakeSyntaxHighlighter::scanBracketEnd(const std::string &line,
                                                       const std::size_t index,
                                                       const std::size_t level) {
        const auto closing = "]" + std::string(level, '=') + "]";
        const auto found = line.find(closing, index);
        return found == std::string::npos ? std::string::npos : found + closing.size();
    }

    std::size_t CMakeSyntaxHighlighter::scanNumber(const std::string &line,
                                                   const std::size_t index,
                                                   bool &malformed) {
        const auto size = line.size();
        auto position = index;
        malformed = false;
        while ((position < size) && (isDigit(line[position]) || (line[position] == '.'))) {
            position++;
        }
        if ((position < size) && isWordChar(line[position])) {
            malformed = true;
            while ((position < size) && (isWordChar(line[position]) || (line[position] == '.'))) {
                position++;
            }
        }
        return position;
    }

    std::size_t CMakeSyntaxHighlighter::scanReference(const std::string &line,
                                                      const std::size_t index) {
        const auto size = line.size();
        auto position = index + 1;
        if (position >= size) {
            return index;
        }
        auto opening = '{';
        auto closing = '}';
        if (line[position] == '<') {
            opening = '<';
            closing = '>';
        } else {
            while ((position < size) && isWordChar(line[position])) {
                position++;
            }
            if ((position >= size) || (line[position] != '{')) {
                return index;
            }
        }
        auto depth = 1;
        position++;
        while ((position < size) && (depth > 0)) {
            if (line[position] == opening) {
                depth++;
            } else if (line[position] == closing) {
                depth--;
            }
            position++;
        }
        return depth == 0 ? position : index;
    }

    std::size_t CMakeSyntaxHighlighter::scanQuoted(const std::string &line,
                                                   const std::size_t index,
                                                   const bool continued,
                                                   std::vector<Token> &tokens,
                                                   bool &unterminated) {
        const auto size = line.size();
        auto position = continued ? index : index + 1;
        auto segment = index;
        unterminated = true;
        while (position < size) {
            if (line[position] == '\\') {
                position = std::min(position + 2, size);
                continue;
            }
            if (line[position] == '$') {
                if (const auto end = scanReference(line, position); end != position) {
                    if (position > segment) {
                        tokens.push_back({segment, position - segment, TokenType::STRING});
                    }
                    tokens.push_back({position,
                                      end - position,
                                      line[position + 1] == '<' ? TokenType::PREPROCESSOR : TokenType::BUILTIN});
                    position = end;
                    segment = position;
                    continue;
                }
            }
            if (line[position] == '"') {
                position++;
                unterminated = false;
                break;
            }
            position++;
        }
        if (position > segment) {
            tokens.push_back({segment, position - segment, TokenType::STRING});
        }
        return position;
    }

    TokenType CMakeSyntaxHighlighter::wordType(const std::string &line,
                                               const std::size_t start,
                                               const std::size_t end) const {
        const auto word = std::string_view{line}.substr(start, end - start);
        auto next = end;
        while ((next < line.size()) && isSpace(line[next])) {
            next++;
        }
        if ((next < line.size()) && (line[next] == '(')) {
            const auto command = etabli::to_lower(std::string{word});
            if (keywords.contains(command)) {
                return TokenType::KEYWORD;
            }
            if (commands.contains(command)) {
                return TokenType::BUILTIN;
            }
            return TokenType::FUNCTION;
        }
        if (constants.contains(word)) {
            return TokenType::CONSTANT;
        }
        if (conditions.contains(word)) {
            return TokenType::KEYWORD;
        }
        if (isUpperCase(word)) {
            return TokenType::TYPE;
        }
        return TokenType::TEXT;
    }

    std::uint32_t CMakeSyntaxHighlighter::tokenize(const std::string &line,
                                                   const std::uint32_t state,
                                                   std::vector<Token> &tokens) const {
        const auto size = line.size();
        auto index = std::size_t{0};

        switch (stateKind(state)) {
        case BRACKET_COMMENT:
        case BRACKET_ARGUMENT: {
            const auto type = stateKind(state) == BRACKET_COMMENT ? TokenType::COMMENT : TokenType::STRING;
            const auto end = scanBracketEnd(line, 0, stateData(state));
            if (end == std::string::npos) {
                if (size > 0) {
                    tokens.push_back({0, size, type});
                }
                return state;
            }
            tokens.push_back({0, end, type});
            index = end;
            break;
        }
        case QUOTED_ARGUMENT: {
            auto unterminated = false;
            const auto end = scanQuoted(line, 0, true, tokens, unterminated);
            if (unterminated) {
                return state;
            }
            index = end;
            break;
        }
        default:
            break;
        }

        while (index < size) {
            const auto c = line[index];
            if (isSpace(c)) {
                index++;
                continue;
            }

            if (c == '#') {
                const auto level = bracketOpenAt(line, index + 1);
                if (level >= 0) {
                    const auto content = index + 1 + static_cast<std::size_t>(level) + 2;
                    const auto end = scanBracketEnd(line, content, static_cast<std::size_t>(level));
                    if (end == std::string::npos) {
                        tokens.push_back({index, size - index, TokenType::COMMENT});
                        return makeState(BRACKET_COMMENT, static_cast<std::size_t>(level));
                    }
                    tokens.push_back({index, end - index, TokenType::COMMENT});
                    index = end;
                    continue;
                }
                tokens.push_back({index, size - index, TokenType::COMMENT});
                return STATE_NONE;
            }

            if (c == '[') {
                const auto level = bracketOpenAt(line, index);
                if (level >= 0) {
                    const auto content = index + static_cast<std::size_t>(level) + 2;
                    const auto end = scanBracketEnd(line, content, static_cast<std::size_t>(level));
                    if (end == std::string::npos) {
                        tokens.push_back({index, size - index, TokenType::STRING});
                        return makeState(BRACKET_ARGUMENT, static_cast<std::size_t>(level));
                    }
                    tokens.push_back({index, end - index, TokenType::STRING});
                    index = end;
                    continue;
                }
            }

            if (c == '"') {
                auto unterminated = false;
                const auto end = scanQuoted(line, index, false, tokens, unterminated);
                if (unterminated) {
                    return makeState(QUOTED_ARGUMENT);
                }
                index = end;
                continue;
            }

            if (c == '$') {
                if (const auto end = scanReference(line, index); end != index) {
                    tokens.push_back(
                        {index, end - index, line[index + 1] == '<' ? TokenType::PREPROCESSOR : TokenType::BUILTIN});
                    index = end;
                    continue;
                }
            }

            if (isDigit(c)) {
                auto malformed = false;
                const auto end = scanNumber(line, index, malformed);
                if (!malformed) {
                    tokens.push_back({index, end - index, TokenType::NUMBER});
                }
                index = end;
                continue;
            }

            if (isWordStart(c)) {
                auto end = index;
                while ((end < size) && isWordChar(line[end])) {
                    end++;
                }
                if (const auto type = wordType(line, index, end); type != TokenType::TEXT) {
                    tokens.push_back({index, end - index, type});
                }
                index = end;
                continue;
            }

            if ((c == '(') || (c == ')')) {
                tokens.push_back({index, 1, TokenType::OPERATOR});
            }
            index++;
        }
        return STATE_NONE;
    }

}
