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

module etabli.edit.sources.syntax_json;

namespace etabli::edit {

    namespace {

        constexpr auto PUNCTUATION{std::string_view{"{}[],:"}};

        bool isSpace(const char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }

        bool isDigit(const char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }

        bool isWordStart(const char c) { return (c == '_') || (std::isalpha(static_cast<unsigned char>(c)) != 0); }

        bool isWordChar(const char c) { return (c == '_') || (std::isalnum(static_cast<unsigned char>(c)) != 0); }

    }

    std::size_t JsonSyntaxHighlighter::scanString(const std::string &line,
                                                  const std::size_t index,
                                                  bool &unterminated) {
        const auto size = line.size();
        auto position = index + 1;
        unterminated = true;
        while (position < size) {
            if (line[position] == '\\') {
                position = std::min(position + 2, size);
                continue;
            }
            if (line[position] == '"') {
                position++;
                unterminated = false;
                break;
            }
            position++;
        }
        return position;
    }

    std::size_t JsonSyntaxHighlighter::scanNumber(const std::string &line,
                                                  const std::size_t index,
                                                  bool &malformed) {
        const auto size = line.size();
        auto position = index;
        malformed = false;
        if (line[position] == '-') {
            position++;
        }
        const auto integer = position;
        while ((position < size) && isDigit(line[position])) {
            position++;
        }
        if (position == integer) {
            malformed = true;
        } else if ((line[integer] == '0') && ((position - integer) > 1)) {
            malformed = true;
        }
        if ((position < size) && (line[position] == '.')) {
            position++;
            const auto fraction = position;
            while ((position < size) && isDigit(line[position])) {
                position++;
            }
            if (position == fraction) {
                malformed = true;
            }
        }
        if ((position < size) && ((line[position] == 'e') || (line[position] == 'E'))) {
            position++;
            if ((position < size) && ((line[position] == '+') || (line[position] == '-'))) {
                position++;
            }
            const auto exponent = position;
            while ((position < size) && isDigit(line[position])) {
                position++;
            }
            if (position == exponent) {
                malformed = true;
            }
        }
        if ((position < size) && isWordChar(line[position])) {
            malformed = true;
            while ((position < size) && isWordChar(line[position])) {
                position++;
            }
        }
        return position;
    }

    bool JsonSyntaxHighlighter::isMemberName(const std::string &line,
                                             std::size_t index) {
        while ((index < line.size()) && isSpace(line[index])) {
            index++;
        }
        return (index < line.size()) && (line[index] == ':');
    }

    std::uint32_t JsonSyntaxHighlighter::tokenize(const std::string &line,
                                                  std::uint32_t,
                                                  std::vector<Token> &tokens) const {
        const auto size = line.size();
        auto index = std::size_t{0};

        while (index < size) {
            const auto c = line[index];
            if (isSpace(c)) {
                index++;
                continue;
            }

            if (c == '"') {
                auto unterminated = false;
                const auto end = scanString(line, index, unterminated);
                const auto type = unterminated ? TokenType::ERROR
                                               : (isMemberName(line, end) ? TokenType::TYPE : TokenType::STRING);
                tokens.push_back({index, end - index, type});
                index = end;
                continue;
            }

            if (isDigit(c) || (c == '-')) {
                auto malformed = false;
                const auto end = scanNumber(line, index, malformed);
                tokens.push_back({index, end - index, malformed ? TokenType::ERROR : TokenType::NUMBER});
                index = end;
                continue;
            }

            if (isWordStart(c)) {
                auto end = index;
                while ((end < size) && isWordChar(line[end])) {
                    end++;
                }
                const auto word = std::string_view{line}.substr(index, end - index);
                const auto literal = (word == "true") || (word == "false") || (word == "null");
                tokens.push_back({index, end - index, literal ? TokenType::CONSTANT : TokenType::ERROR});
                index = end;
                continue;
            }

            tokens.push_back(
                {index, 1, PUNCTUATION.find(c) == std::string_view::npos ? TokenType::ERROR : TokenType::OPERATOR});
            index++;
        }
        return STATE_NONE;
    }

}
