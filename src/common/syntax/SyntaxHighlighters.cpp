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

module etabli.syntax_highlighters;
import std;
import etabli.syntax;
import etabli.syntax_cmake;
import etabli.syntax_cpp;
import etabli.syntax_css;
import etabli.syntax_dart;
import etabli.syntax_desktop;
import etabli.syntax_diff;
import etabli.syntax_dox;
import etabli.syntax_env;
import etabli.syntax_go;
import etabli.syntax_go_mod;
import etabli.syntax_html;
import etabli.syntax_http;
import etabli.syntax_ignore;
import etabli.syntax_js;
import etabli.syntax_json;
import etabli.syntax_log;
import etabli.syntax_lua;
import etabli.syntax_markdown;
import etabli.syntax_postgre_sql;
import etabli.syntax_power_shell;
import etabli.syntax_python;
import etabli.syntax_shell;
import etabli.syntax_slang;
import etabli.syntax_svg;
import etabli.syntax_toml;
import etabli.syntax_xml;
import etabli.syntax_yaml;
import etabli.utils;
namespace etabli {
    namespace {
        std::string_view nextShebangWord(std::string_view &line) {
            constexpr std::string_view whitespace{" \t\r"};
            const auto start = line.find_first_not_of(whitespace);
            if (start == std::string_view::npos) {
                line = {};
                return {};
            }
            line.remove_prefix(start);
            const auto word = line.substr(0, line.find_first_of(whitespace));
            line.remove_prefix(word.size());
            return word;
        }

        bool isShellShebang(std::string_view line) {
            if (!line.starts_with("#!")) {
                return false;
            }
            line.remove_prefix(2);
            auto interpreter = nextShebangWord(line);
            interpreter = interpreter.substr(interpreter.find_last_of('/') + 1);
            if (interpreter == "env") {
                interpreter = nextShebangWord(line);
                if (interpreter == "-S" || interpreter == "--split-string") {
                    interpreter = nextShebangWord(line);
                }
            }
            constexpr auto shells = std::array<std::string_view, 7>{"sh", "bash", "dash", "ash", "ksh", "mksh", "zsh"};
            return std::ranges::contains(shells, interpreter);
        }
    }

    void SyntaxHighlighters::add(const std::shared_ptr<SyntaxHighlighter> &highlighter) {
        if (highlighter == nullptr) {
            return;
        }
        remove(highlighter->getLanguage());
        registry().push_back(highlighter);
    }

    void SyntaxHighlighters::remove(const std::string &language) {
        std::erase_if(registry(), [&language](const auto &highlighter) {
            return highlighter->getLanguage() == language;
        });
    }

    std::shared_ptr<SyntaxHighlighter> SyntaxHighlighters::byLanguage(const std::string &language) {
        const auto it = std::ranges::find_if(registry(), [&language](const auto &highlighter) {
            return highlighter->getLanguage() == language;
        });
        return it == registry().end() ? nullptr : *it;
    }

    std::map<std::string, std::string> SyntaxHighlighters::extensionAssociations;
    std::map<std::string, std::string> SyntaxHighlighters::fileNameAssociations;

    std::shared_ptr<SyntaxHighlighter> SyntaxHighlighters::byFileName(
        const std::string &fileName,
        const std::string_view firstLine) {
        const auto separator = fileName.find_last_of("/\\");
        const auto basename = etabli::to_lower(
            separator == std::string::npos ? fileName : fileName.substr(separator + 1));
        if (const auto found = fileNameAssociations.find(basename); found != fileNameAssociations.end()) {
            if (const auto syntax = byLanguage(found->second)) {
                return syntax;
            }
        }
        auto extension = etabli::to_lower(std::filesystem::path(basename).extension().string());

        if (extension.empty() && basename.starts_with('.') && basename.size() > 1) {
            extension = basename;
        }
        if (!extension.empty()) {
            const auto found = extensionAssociations.find(extension.substr(1));
            if (found != extensionAssociations.end()) {
                if (const auto syntax = byLanguage(found->second)) {
                    return syntax;
                }
            }
        }
        const auto it = std::ranges::find_if(registry(), [&fileName](const auto &highlighter) {
            return highlighter->matches(fileName);
        });
        if (it != registry().end()) {
            return *it;
        }
        if (!basename.empty() && extension.empty() && isShellShebang(firstLine)) {
            return byLanguage("Shell");
        }
        return nullptr;
    }

    std::vector<std::string> SyntaxHighlighters::getLanguages() {
        auto languages = std::vector<std::string>{};
        languages.reserve(registry().size());
        for (const auto &highlighter : registry()) {
            languages.push_back(highlighter->getLanguage());
        }
        return languages;
    }

    std::vector<std::shared_ptr<SyntaxHighlighter>> &SyntaxHighlighters::registry() {
        static std::vector<std::shared_ptr<SyntaxHighlighter>> highlighters{
            std::make_shared<LuaSyntaxHighlighter>(),        std::make_shared<CppSyntaxHighlighter>(),
            std::make_shared<DiffSyntaxHighlighter>(),       std::make_shared<DoxSyntaxHighlighter>(),
            std::make_shared<DartSyntaxHighlighter>(),       std::make_shared<DesktopSyntaxHighlighter>(),
            std::make_shared<EnvSyntaxHighlighter>(),        std::make_shared<GoSyntaxHighlighter>(),
            std::make_shared<GoModSyntaxHighlighter>(),      std::make_shared<PythonSyntaxHighlighter>(),
            std::make_shared<JsSyntaxHighlighter>(),         std::make_shared<JsonSyntaxHighlighter>(),
            std::make_shared<HttpSyntaxHighlighter>(),       std::make_shared<YamlSyntaxHighlighter>(),
            std::make_shared<TomlSyntaxHighlighter>(),       std::make_shared<PostgreSqlSyntaxHighlighter>(),
            std::make_shared<SlangSyntaxHighlighter>(),      std::make_shared<CMakeSyntaxHighlighter>(),
            std::make_shared<IgnoreSyntaxHighlighter>(),     std::make_shared<MarkdownSyntaxHighlighter>(),
            std::make_shared<SvgSyntaxHighlighter>(),        std::make_shared<XmlSyntaxHighlighter>(),
            std::make_shared<HtmlSyntaxHighlighter>(),       std::make_shared<CssSyntaxHighlighter>(),
            std::make_shared<ShellSyntaxHighlighter>(),      std::make_shared<LogSyntaxHighlighter>(),
            std::make_shared<PowerShellSyntaxHighlighter>(),
        };
        return highlighters;
    }
}
