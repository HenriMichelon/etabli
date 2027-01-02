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

module etabli.edit.projects.cmake.diagnostics;

import std;
import etabli.edit.sources.lsp_types;
import etabli.log;

namespace etabli::edit {
    namespace {
        std::optional<std::size_t> sourceIndex(const std::ssub_match &match) {
            const auto digits = match.str();
            auto value = std::size_t{};
            const auto end = digits.data() + digits.size();
            const auto result = std::from_chars(digits.data(), end, value);
            if (result.ec != std::errc{} || result.ptr != end || value == 0) {
                return {};
            }
            return value - 1;
        }

        std::filesystem::path resolvePath(
            const std::string &name,
            const std::filesystem::path &firstDirectory,
            const std::filesystem::path &secondDirectory) {
            const auto path = std::filesystem::path{std::u8string{name.begin(), name.end()}};
            if (path.is_absolute()) {
                return path.lexically_normal();
            }
            auto error = std::error_code{};
            const auto first = (firstDirectory / path).lexically_normal();
            if (std::filesystem::is_regular_file(first, error)) {
                return first;
            }
            const auto second = (secondDirectory / path).lexically_normal();
            return std::filesystem::is_regular_file(second, error) ? second : first;
        }
    }

    std::optional<CMakeDiagnostic> parseCMakeDiagnostic(
        const std::string &line,
        const std::filesystem::path &sourceDirectory,
        const std::filesystem::path &buildDirectory,
        const bool configuring) {
        static const std::regex cmake{
            R"(^\s*CMake (Error|Warning)(?: \([^)]+\))? (?:at|in) (.+?):([0-9]+)(?:\s+\([^)]*\))?:)"};
        static const std::regex gccClang{
            R"(^\s*(.+?):([0-9]+)(?::([0-9]+))?:\s*(fatal error|error|warning|note|remark):)"};
        static const std::regex msvc{
            R"(^\s*(?:[0-9]+>\s*)?(.+?)\(([0-9]+)(?:,([0-9]+))?\)\s*:\s*(fatal error|error|warning|note)(?:\s+[A-Z]+[0-9]+)?\s*:)"};

        auto match = std::smatch{};
        auto path = std::string{};
        auto severity = std::string{};
        auto row = std::optional<std::size_t>{};
        auto column = std::size_t{};
        const auto cmakeMessage = std::regex_search(line, match, cmake);
        if (cmakeMessage) {
            severity = match[1].str();
            path = match[2].str();
            row = sourceIndex(match[3]);
        } else if (std::regex_search(line, match, gccClang) || std::regex_search(line, match, msvc)) {
            path = match[1].str();
            row = sourceIndex(match[2]);
            column = sourceIndex(match[3]).value_or(0);
            severity = match[4].str();
        }
        if (!row || path.empty() || (path.front() == '<' && path.back() == '>')) {
            return {};
        }

        const auto level = severity == "Warning" || severity == "warning" ? LogLevel::WARNING
                           : severity == "note" || severity == "remark"   ? LogLevel::INFO
                                                                          : LogLevel::ERROR;
        const auto fromSource = configuring || cmakeMessage;
        const auto &firstDirectory = fromSource ? sourceDirectory : buildDirectory;
        const auto &secondDirectory = fromSource ? buildDirectory : sourceDirectory;
        return CMakeDiagnostic{level, {resolvePath(path, firstDirectory, secondDirectory), *row, column}};
    }
}
