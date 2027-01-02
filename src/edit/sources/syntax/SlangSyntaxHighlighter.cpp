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

module etabli.edit.sources.syntax_slang;

namespace etabli::edit {

    namespace {

        bool isSpace(const char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }

        bool isDigit(const char c) { return std::isdigit(static_cast<unsigned char>(c)) != 0; }

        bool isHexDigit(const char c) { return std::isxdigit(static_cast<unsigned char>(c)) != 0; }

        bool isWordStart(const char c) { return (c == '_') || (std::isalpha(static_cast<unsigned char>(c)) != 0); }

        bool isWordChar(const char c) { return (c == '_') || (std::isalnum(static_cast<unsigned char>(c)) != 0); }

        bool isSpliced(const std::string &line) { return line.ends_with('\\'); }

        std::size_t skipSpaces(const std::string &line,
                               std::size_t index) {
            while ((index < line.size()) && isSpace(line[index])) {
                index++;
            }
            return index;
        }

        std::size_t operatorLength(const std::string &line,
                                   const std::size_t index) {
            static constexpr auto threeBytes = std::array{"<<=", ">>=", "..."};
            static constexpr auto twoBytes = std::array{"::", "->", "++", "--", "<<", ">>", "<=", ">=", "==", "!=",
                                                        "&&", "||", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^="};
            for (const auto *op : threeBytes) {
                if (line.compare(index, 3, op) == 0) {
                    return 3;
                }
            }
            for (const auto *op : twoBytes) {
                if (line.compare(index, 2, op) == 0) {
                    return 2;
                }
            }
            return 1;
        }

        constexpr auto VECTOR_BASES = std::array<std::string_view, 13>{"bool",
                                                                       "int",
                                                                       "uint",
                                                                       "half",
                                                                       "float",
                                                                       "double",
                                                                       "int8_t",
                                                                       "uint8_t",
                                                                       "int16_t",
                                                                       "uint16_t",
                                                                       "int64_t",
                                                                       "uint64_t",
                                                                       "float16_t"};

        std::set<std::string,
                 std::less<>>
        vectorTypes() {
            auto names = std::set<std::string, std::less<>>{};
            for (const auto &base : VECTOR_BASES) {
                names.emplace(base);
                for (auto rows = 1; rows <= 4; rows++) {
                    names.emplace(std::format("{}{}", base, rows));
                    for (auto columns = 1; columns <= 4; columns++) {
                        names.emplace(std::format("{}{}x{}", base, rows, columns));
                    }
                }
            }
            return names;
        }

    }

    SlangSyntaxHighlighter::SlangSyntaxHighlighter()
        : keywords{"as",
                   "associatedtype",
                   "break",
                   "case",
                   "cbuffer",
                   "centroid",
                   "class",
                   "column_major",
                   "const",
                   "continue",
                   "default",
                   "discard",
                   "do",
                   "dynamic_uniform",
                   "each",
                   "else",
                   "enum",
                   "export",
                   "extension",
                   "extern",
                   "for",
                   "func",
                   "globallycoherent",
                   "goto",
                   "groupshared",
                   "if",
                   "implementing",
                   "import",
                   "in",
                   "include",
                   "inline",
                   "inout",
                   "interface",
                   "internal",
                   "is",
                   "let",
                   "linear",
                   "module",
                   "namespace",
                   "new",
                   "no_diff",
                   "nointerpolation",
                   "noperspective",
                   "operator",
                   "out",
                   "override",
                   "packoffset",
                   "precise",
                   "private",
                   "property",
                   "public",
                   "register",
                   "return",
                   "row_major",
                   "sample",
                   "sizeof",
                   "snorm",
                   "static",
                   "struct",
                   "switch",
                   "tbuffer",
                   "throw",
                   "try",
                   "typealias",
                   "typedef",
                   "uniform",
                   "unorm",
                   "using",
                   "var",
                   "virtual",
                   "volatile",
                   "where",
                   "while",
                   "__exported",
                   "__generic",
                   "__init",
                   "__subscript",
                   "__target_switch"},
          constants{"true",
                    "false",
                    "none",
                    "null",
                    "nullptr",
                    "this",
                    "This",
                    "__FILE__",
                    "__LINE__"},
          types{vectorTypes()},
          builtins{"abs",
                   "acos",
                   "all",
                   "AllMemoryBarrier",
                   "AllMemoryBarrierWithGroupSync",
                   "any",
                   "asdouble",
                   "asfloat",
                   "asin",
                   "asint",
                   "asuint",
                   "atan",
                   "atan2",
                   "ceil",
                   "clamp",
                   "clip",
                   "cos",
                   "cosh",
                   "countbits",
                   "cross",
                   "ddx",
                   "ddx_coarse",
                   "ddx_fine",
                   "ddy",
                   "ddy_coarse",
                   "ddy_fine",
                   "degrees",
                   "determinant",
                   "DeviceMemoryBarrier",
                   "DeviceMemoryBarrierWithGroupSync",
                   "distance",
                   "dot",
                   "dst",
                   "exp",
                   "exp2",
                   "f16tof32",
                   "f32tof16",
                   "faceforward",
                   "firstbithigh",
                   "firstbitlow",
                   "floor",
                   "fmod",
                   "frac",
                   "frexp",
                   "fwidth",
                   "GroupMemoryBarrier",
                   "GroupMemoryBarrierWithGroupSync",
                   "InterlockedAdd",
                   "InterlockedAnd",
                   "InterlockedCompareExchange",
                   "InterlockedCompareStore",
                   "InterlockedExchange",
                   "InterlockedMax",
                   "InterlockedMin",
                   "InterlockedOr",
                   "InterlockedXor",
                   "isfinite",
                   "isinf",
                   "isnan",
                   "ldexp",
                   "length",
                   "lerp",
                   "lit",
                   "log",
                   "log10",
                   "log2",
                   "mad",
                   "max",
                   "min",
                   "modf",
                   "mul",
                   "NonUniformResourceIndex",
                   "normalize",
                   "pow",
                   "printf",
                   "QuadReadAcrossDiagonal",
                   "QuadReadAcrossX",
                   "QuadReadAcrossY",
                   "QuadReadLaneAt",
                   "radians",
                   "rcp",
                   "reflect",
                   "refract",
                   "reversebits",
                   "round",
                   "rsqrt",
                   "saturate",
                   "sign",
                   "sin",
                   "sincos",
                   "sinh",
                   "smoothstep",
                   "sqrt",
                   "step",
                   "tan",
                   "tanh",
                   "transpose",
                   "trunc",
                   "WaveActiveAllTrue",
                   "WaveActiveAnyTrue",
                   "WaveActiveBallot",
                   "WaveActiveMax",
                   "WaveActiveMin",
                   "WaveActiveProduct",
                   "WaveActiveSum",
                   "WaveGetLaneCount",
                   "WaveGetLaneIndex",
                   "WaveIsFirstLane",
                   "WavePrefixProduct",
                   "WavePrefixSum",
                   "WaveReadLaneAt",
                   "WaveReadLaneFirst"} {
        addTypes({"void",
                  "String",
                  "min10float",
                  "min16float",
                  "min16int",
                  "min16uint",
                  "float32_t",
                  "float64_t",
                  "vector",
                  "matrix",
                  "Array",
                  "Tuple",
                  "Optional",
                  "Ptr",
                  "Atomic",
                  "DiffPair",
                  "ConstantBuffer",
                  "ParameterBlock",
                  "SamplerState",
                  "SamplerComparisonState",
                  "Buffer",
                  "RWBuffer",
                  "ByteAddressBuffer",
                  "RWByteAddressBuffer",
                  "StructuredBuffer",
                  "RWStructuredBuffer",
                  "AppendStructuredBuffer",
                  "ConsumeStructuredBuffer",
                  "Texture1D",
                  "Texture1DArray",
                  "Texture2D",
                  "Texture2DArray",
                  "Texture2DMS",
                  "Texture2DMSArray",
                  "Texture3D",
                  "TextureCube",
                  "TextureCubeArray",
                  "RWTexture1D",
                  "RWTexture1DArray",
                  "RWTexture2D",
                  "RWTexture2DArray",
                  "RWTexture3D",
                  "RaytracingAccelerationStructure",
                  "RayDesc",
                  "RayQuery",
                  "InputPatch",
                  "OutputPatch",
                  "PointStream",
                  "LineStream",
                  "TriangleStream"});
    }

    void SlangSyntaxHighlighter::addTypes(const std::vector<std::string> &names) {
        types.insert(names.begin(), names.end());
    }

    void SlangSyntaxHighlighter::addBuiltins(const std::vector<std::string> &names) {
        builtins.insert(names.begin(), names.end());
    }

    std::size_t SlangSyntaxHighlighter::scanNumber(const std::string &line,
                                                   const std::size_t index,
                                                   bool &malformed) {
        const auto size = line.size();
        auto position = index;
        const auto *exponent = "eE";
        auto integerOnly = false;
        malformed = false;
        if ((line[position] == '0') && ((position + 1) < size) &&
            ((line[position + 1] == 'x') || (line[position + 1] == 'X'))) {
            position += 2;
            exponent = "pP";
            while ((position < size) && isHexDigit(line[position])) {
                position++;
            }
        } else if ((line[position] == '0') && ((position + 1) < size) &&
                   ((line[position + 1] == 'b') || (line[position + 1] == 'B'))) {
            position += 2;
            integerOnly = true;
            while ((position < size) && ((line[position] == '0') || (line[position] == '1'))) {
                position++;
            }
        } else {
            while ((position < size) && (isDigit(line[position]) || (line[position] == '.'))) {
                position++;
            }
        }
        if (!integerOnly && (position < size) && ((line[position] == exponent[0]) || (line[position] == exponent[1]))) {
            position++;
            if ((position < size) && ((line[position] == '+') || (line[position] == '-'))) {
                position++;
            }
            const auto digits = position;
            while ((position < size) && isDigit(line[position])) {
                position++;
            }
            if (position == digits) {
                malformed = true;
            }
        }
        while ((position < size) && isWordChar(line[position])) {
            position++;
        }
        return position;
    }

    std::size_t SlangSyntaxHighlighter::scanAttribute(const std::string &line,
                                                      const std::size_t index,
                                                      std::vector<Token> &tokens) {
        auto position = index + 1;
        if ((position < line.size()) && (line[position] == '[')) {
            position++;
        }
        tokens.push_back({index, position - index, TokenType::OPERATOR});
        const auto start = skipSpaces(line, position);
        auto end = start;
        while (end < line.size()) {
            if (isWordChar(line[end])) {
                end++;
            } else if (line.compare(end, 2, "::") == 0) {
                end += 2;
            } else {
                break;
            }
        }
        if (end > start) {
            tokens.push_back({start, end - start, TokenType::PREPROCESSOR});
        }
        return end;
    }

    std::size_t SlangSyntaxHighlighter::scanPreprocessor(const std::string &line,
                                                         const std::size_t index,
                                                         std::vector<Token> &tokens) {
        auto position = skipSpaces(line, index + 1);
        auto end = position;
        while ((end < line.size()) && isWordChar(line[end])) {
            end++;
        }
        const auto directive = std::string_view{line}.substr(position, end - position);
        tokens.push_back({index, std::max(end - index, std::size_t{1}), TokenType::PREPROCESSOR});
        if (directive != "include") {
            return end;
        }
        position = skipSpaces(line, end);
        if ((position >= line.size()) || (line[position] != '<')) {
            return end;
        }
        const auto closing = line.find('>', position);
        const auto header = closing == std::string::npos ? line.size() : closing + 1;
        tokens.push_back({position, header - position, TokenType::STRING});
        return header;
    }

    TokenType SlangSyntaxHighlighter::wordType(const std::string &line,
                                               const std::size_t start,
                                               const std::size_t end,
                                               const std::string &previous) const {
        const auto word = std::string_view{line}.substr(start, end - start);
        if (constants.contains(word)) {
            return TokenType::CONSTANT;
        }
        if (keywords.contains(word)) {
            return TokenType::KEYWORD;
        }
        if (types.contains(word)) {
            return TokenType::TYPE;
        }
        if (builtins.contains(word)) {
            return TokenType::BUILTIN;
        }
        if (word.starts_with(SEMANTIC_PREFIX)) {
            return TokenType::CONSTANT;
        }
        if ((previous == "struct") || (previous == "class") || (previous == "interface") || (previous == "enum") ||
            (previous == "extension") || (previous == "namespace") || (previous == "typealias") ||
            (previous == "typedef") || (previous == "associatedtype")) {
            return TokenType::TYPE;
        }
        if (line.compare(end, 2, "::") == 0) {
            return TokenType::TYPE;
        }
        const auto next = skipSpaces(line, end);
        if ((next < line.size()) && (line[next] == '(')) {
            return TokenType::FUNCTION;
        }
        return TokenType::TEXT;
    }

    std::uint32_t SlangSyntaxHighlighter::tokenize(const std::string &line,
                                                   const std::uint32_t state,
                                                   std::vector<Token> &tokens) const {
        const auto size = line.size();
        auto index = std::size_t{0};
        auto preprocessor = false;

        switch (static_cast<Continuation>(state)) {
        case BLOCK_COMMENT: {
            const auto found = line.find("*/");
            if (found == std::string::npos) {
                if (size > 0) {
                    tokens.push_back({0, size, TokenType::COMMENT});
                }
                return state;
            }
            tokens.push_back({0, found + 2, TokenType::COMMENT});
            index = found + 2;
            break;
        }
        case LINE_COMMENT: {
            if (size > 0) {
                tokens.push_back({0, size, TokenType::COMMENT});
            }
            return isSpliced(line) ? state : STATE_NONE;
        }
        case STRING:
        case CHARACTER: {
            const auto quote = static_cast<Continuation>(state) == STRING ? '"' : '\'';
            auto unterminated = false;
            auto continued = false;
            const auto end = scanString(line, 0, quote, unterminated, continued);
            tokens.push_back({0, end, unterminated ? TokenType::ERROR : TokenType::STRING});
            if (continued) {
                return state;
            }
            index = end;
            break;
        }
        case PREPROCESSOR:
            preprocessor = true;
            break;
        default:
            break;
        }

        auto atLineStart = index == 0;
        auto previous = std::string{};
        while (index < size) {
            const auto c = line[index];
            if (isSpace(c)) {
                index++;
                continue;
            }

            if ((c == '/') && ((index + 1) < size) && (line[index + 1] == '/')) {
                tokens.push_back({index, size - index, TokenType::COMMENT});
                return isSpliced(line) ? LINE_COMMENT : STATE_NONE;
            }

            if ((c == '/') && ((index + 1) < size) && (line[index + 1] == '*')) {
                const auto found = line.find("*/", index + 2);
                if (found == std::string::npos) {
                    tokens.push_back({index, size - index, TokenType::COMMENT});
                    return BLOCK_COMMENT;
                }
                tokens.push_back({index, found + 2 - index, TokenType::COMMENT});
                index = found + 2;
                continue;
            }

            if ((c == '#') && atLineStart && !preprocessor) {
                index = scanPreprocessor(line, index, tokens);
                preprocessor = true;
                atLineStart = false;
                continue;
            }

            if ((c == '[') && atLineStart) {
                index = scanAttribute(line, index, tokens);
                atLineStart = false;
                continue;
            }
            atLineStart = false;

            if ((c == '"') || (c == '\'')) {
                auto unterminated = false;
                auto continued = false;
                const auto end = scanString(line, index + 1, c, unterminated, continued);
                tokens.push_back({index, end - index, unterminated ? TokenType::ERROR : TokenType::STRING});
                if (continued) {
                    return c == '"' ? STRING : CHARACTER;
                }
                index = end;
                continue;
            }

            if (isDigit(c) || ((c == '.') && ((index + 1) < size) && isDigit(line[index + 1]))) {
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
                const auto type = wordType(line, index, end, previous);
                if (type != TokenType::TEXT) {
                    tokens.push_back({index, end - index, type});
                }
                previous = line.substr(index, end - index);
                index = end;
                continue;
            }

            const auto length = operatorLength(line, index);
            tokens.push_back({index, length, TokenType::OPERATOR});
            if (line.compare(index, length, "::") != 0) {
                previous.clear();
            }
            index += length;
        }
        return preprocessor && isSpliced(line) ? PREPROCESSOR : STATE_NONE;
    }

}
