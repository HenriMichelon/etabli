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

module etabli.edit.sources.syntax;

import etabli.utils;

namespace etabli::edit {

    std::size_t SyntaxHighlighter::scanString(const std::string &line,
                                              const std::size_t index,
                                              const char quote,
                                              bool &unterminated,
                                              bool &continued) {
        const auto size = line.size();
        auto position = index;
        unterminated = false;
        continued = false;
        while (position < size) {
            if (line[position] == '\\') {
                if ((position + 1) >= size) {
                    continued = true;
                    return size;
                }
                position += 2;
                continue;
            }
            if (line[position] == quote) {
                return position + 1;
            }
            position++;
        }
        unterminated = true;
        return size;
    }

    const std::string &SyntaxHighlighter::getLineComment() const {
        static const auto none = std::string{};
        return none;
    }

    const std::vector<std::string> &SyntaxHighlighter::getFileNames() const {
        static const auto none = std::vector<std::string>{};
        return none;
    }

    const BlockComment &SyntaxHighlighter::getBlockComment() const {
        static const auto none = BlockComment{};
        return none;
    }

    std::vector<FoldRange> SyntaxHighlighter::foldingRanges(
        const std::vector<std::string> &lines,
        const std::span<const std::span<const Token>> tokens) const {
        auto result = std::vector<FoldRange>{};
        auto code = lines;
        for (auto index = std::size_t{0}; index < code.size(); ++index) {
            auto &line = code[index];
            for (const auto &token : tokens[index]) {
                if ((token.type != TokenType::STRING) && (token.type != TokenType::COMMENT)) {
                    continue;
                }
                const auto end = std::min(line.size(), token.start + token.length);
                for (auto i = token.start; i < end; ++i) {
                    line[i] = ' ';
                }
            }
        }
        const auto add = [&result](std::size_t first, std::size_t last) {
            if (last > first) {
                result.push_back({first, last});
            }
        };
        const auto &language = getLanguage();
        if (language == "Python") {
            auto blocks = std::vector<std::pair<std::size_t, std::size_t>>{};
            auto previous = std::size_t{0};
            for (auto i = std::size_t{0}; i < code.size(); ++i) {
                const auto start = code[i].find_first_not_of(" \t\r");
                if (start == std::string::npos) {
                    continue;
                }
                auto indent = std::size_t{0};
                for (auto j = std::size_t{0}; j < start; ++j) {
                    indent += code[i][j] == '\t' ? 8 - indent % 8 : 1;
                }
                while (!blocks.empty() && indent <= blocks.back().second) {
                    add(blocks.back().first, previous);
                    blocks.pop_back();
                }
                if (code[i][code[i].find_last_not_of(" \t\r")] == ':') {
                    blocks.emplace_back(i, indent);
                }
                previous = i;
            }
            for (const auto &block : blocks) {
                add(block.first, previous);
            }
        } else if (language == "Lua" || language == "CMake") {
            auto blocks = std::vector<std::size_t>{};
            auto skipThen = false;
            const auto words = std::regex{"[A-Za-z_][A-Za-z_0-9]*"};
            for (auto i = std::size_t{0}; i < code.size(); ++i) {
                for (auto it = std::sregex_iterator{code[i].begin(), code[i].end(), words};
                     it != std::sregex_iterator{};
                     ++it) {
                    auto word = etabli::to_lower(it->str());
                    auto open = language == "Lua"
                                    ? (word == "function" || word == "then" || word == "do" || word == "repeat")
                                    : (word == "function" || word == "macro" || word == "if" || word == "foreach" ||
                                       word == "while" || word == "block");
                    const auto close = language == "Lua"
                                           ? (word == "end" || word == "until")
                                           : (word == "endfunction" || word == "endmacro" || word == "endif" ||
                                              word == "endforeach" || word == "endwhile" || word == "endblock");
                    if (language == "Lua") {
                        if (word == "elseif") {
                            skipThen = true;
                        }
                        if (word == "then" && skipThen) {
                            open = false;
                            skipThen = false;
                        }
                    }
                    if (close && !blocks.empty()) {
                        add(blocks.back(), i);
                        blocks.pop_back();
                    }
                    if (open) {
                        blocks.push_back(i);
                    }
                    if (language == "CMake") {
                        break;
                    }
                }
            }
        } else if (language == "XML" || language == "HTML" || language == "SVG") {
            auto blocks = std::vector<std::pair<std::string, std::size_t>>{};
            const auto tags = std::regex{"<(/?)([A-Za-z_][A-Za-z_0-9:.-]*)[^>]*>"};
            const auto voidTags = std::set<std::string>{"area",
                                                        "base",
                                                        "br",
                                                        "col",
                                                        "embed",
                                                        "hr",
                                                        "img",
                                                        "input",
                                                        "link",
                                                        "meta",
                                                        "param",
                                                        "source",
                                                        "track",
                                                        "wbr"};

            auto text = std::string{};
            auto offsets = std::vector<std::size_t>{};
            for (const auto &line : code) {
                offsets.push_back(text.size());
                text += line + '\n';
            }
            for (auto it = std::sregex_iterator{text.begin(), text.end(), tags}; it != std::sregex_iterator{}; ++it) {
                const auto rowAt = [&offsets](const std::size_t offset) {
                    return static_cast<std::size_t>(std::ranges::upper_bound(offsets, offset) - offsets.begin() - 1);
                };
                const auto first = rowAt(static_cast<std::size_t>(it->position()));
                auto name = (*it)[2].str();
                if (language == "HTML") {
                    name = etabli::to_lower(name);
                }
                if (!(*it)[1].str().empty()) {
                    if (!blocks.empty() && blocks.back().first == name) {
                        add(blocks.back().second, rowAt(static_cast<std::size_t>(it->position() + it->length() - 1)));
                        blocks.pop_back();
                    }
                } else if (!it->str().ends_with("/>") && !(language == "HTML" && voidTags.contains(name))) {
                    blocks.emplace_back(name, first);
                }
            }
        } else if (language == "Markdown") {
            auto fence = std::string{};
            auto opening = std::size_t{0};
            for (auto i = std::size_t{0}; i < lines.size(); ++i) {
                const auto start = lines[i].find_first_not_of(" \t");
                if (start == std::string::npos) {
                    continue;
                }
                const auto tail = lines[i].substr(start);
                if (fence.empty()) {
                    if (tail.starts_with("```") || tail.starts_with("~~~")) {
                        fence = tail.substr(0, tail.find_first_not_of(tail.front()));
                        opening = i;
                    }
                } else if (tail.starts_with(fence) &&
                           tail.find_first_not_of(fence.front() + std::string{" \t\r"}) == std::string::npos) {
                    add(opening, i);
                    fence.clear();
                }
            }
        } else if (language == "C++" || language == "JavaScript" || language == "JSON" || language == "CSS" ||
                   language == "Slang") {
            auto blocks = std::vector<std::pair<char, std::size_t>>{};
            for (auto i = std::size_t{0}; i < code.size(); ++i) {
                for (const auto c : code[i]) {
                    if (c == '{' || c == '[' || c == '(') {
                        blocks.emplace_back(c, i);
                    }
                    if ((c == '}' || c == ']' || c == ')') && !blocks.empty()) {
                        const auto expected = c == '}' ? '{' : c == ']' ? '[' : '(';
                        if (blocks.back().first == expected) {
                            add(blocks.back().second, i);
                            blocks.pop_back();
                        }
                    }
                }
            }
        }
        std::ranges::sort(result, [](const auto &a, const auto &b) {
            return a.first != b.first ? a.first < b.first : a.last > b.last;
        });

        auto unique = std::vector<FoldRange>{};
        for (const auto &range : result) {
            if (unique.empty() || unique.back().first != range.first) {
                unique.push_back(range);
            }
        }
        return unique;
    }

    bool SyntaxHighlighter::matches(const std::string &filePath) const {
        const auto separator = filePath.find_last_of("/\\");
        const auto fileName = etabli::to_lower(separator == std::string::npos ? filePath
                                                                              : filePath.substr(separator + 1));
        for (const auto &candidate : getFileNames()) {
            if (fileName == etabli::to_lower(candidate)) {
                return true;
            }
        }
        const auto dot = fileName.find_last_of('.');
        if ((dot == std::string::npos) || ((dot + 1) >= fileName.size())) {
            return false;
        }
        const auto extension = fileName.substr(dot + 1);
        return std::ranges::find(getFileExtensions(), extension) != getFileExtensions().end();
    }

}
