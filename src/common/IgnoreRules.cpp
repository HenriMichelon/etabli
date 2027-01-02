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

module etabli.ignore_rules;

import std;

namespace etabli {

    bool escaped(
        std::string_view line,
        std::size_t pos) {
        std::size_t count{0};
        while (pos > 0 && line[--pos] == '\\') {
            ++count;
        }
        return count % 2 != 0;
    }

    bool characterClass(
        std::string_view name,
        unsigned char c) {
        if (name == "alnum") {
            return std::isalnum(c);
        }
        if (name == "alpha") {
            return std::isalpha(c);
        }
        if (name == "blank") {
            return c == ' ' || c == '\t';
        }
        if (name == "cntrl") {
            return std::iscntrl(c);
        }
        if (name == "digit") {
            return std::isdigit(c);
        }
        if (name == "graph") {
            return std::isgraph(c);
        }
        if (name == "lower") {
            return std::islower(c);
        }
        if (name == "print") {
            return std::isprint(c);
        }
        if (name == "punct") {
            return std::ispunct(c);
        }
        if (name == "space") {
            return std::isspace(c);
        }
        if (name == "upper") {
            return std::isupper(c);
        }
        if (name == "xdigit") {
            return std::isxdigit(c);
        }
        return false;
    }

    std::size_t bracket(
        std::string_view pattern,
        std::size_t i,
        char c,
        bool &matched) {
        ++i;
        bool negate = i < pattern.size() && (pattern[i] == '!' || pattern[i] == '^');
        if (negate) {
            ++i;
        }
        bool found{false}, first{true};
        while (i < pattern.size() && (pattern[i] != ']' || first)) {
            first = false;
            if (pattern.substr(i).starts_with("[:")) {
                const auto end = pattern.find(":]", i + 2);
                if (end == std::string_view::npos) {
                    return end;
                }
                found |= characterClass(pattern.substr(i + 2, end - i - 2), static_cast<unsigned char>(c));
                i = end + 2;
                continue;
            }
            auto low = pattern[i];
            if (low == '\\' && i + 1 < pattern.size()) {
                low = pattern[++i];
            }
            if (i + 2 < pattern.size() && pattern[i + 1] == '-' && pattern[i + 2] != ']') {
                i += 2;
                auto high = pattern[i];
                if (high == '\\' && i + 1 < pattern.size()) {
                    high = pattern[++i];
                }
                found |= c >= low && c <= high;
            } else {
                found |= c == low;
            }
            ++i;
        }
        if (i == pattern.size()) {
            return std::string_view::npos;
        }
        matched = c != '/' && found != negate;
        return i + 1;
    }

    IgnoreRules::IgnoreRules(const std::vector<std::string> &lines) {
        for (auto line : lines) {
            if (line.ends_with('\r')) {
                line.pop_back();
            }
            while (!line.empty() && line.back() == ' ' && !escaped(line, line.size() - 1)) {
                line.pop_back();
            }
            if (line.empty() || line.front() == '#') {
                continue;
            }
            Rule rule;
            if (line.front() == '!') {
                rule.negated = true;
                line.erase(0, 1);
            }
            if (line.empty()) {
                continue;
            }
            if (line.back() == '/' && !escaped(line, line.size() - 1)) {
                rule.directoryOnly = true;
                line.pop_back();
            }
            rule.anchored = line.find('/') != std::string::npos;
            if (line.starts_with('/')) {
                line.erase(0, 1);
            }
            if (line.empty()) {
                continue;
            }
            rule.pattern = std::move(line);
            rules.push_back(std::move(rule));
        }
    }

    bool IgnoreRules::matchGlob(
        std::string_view pattern,
        std::string_view path) {
        if (pattern.find_first_of("*?[\\") == std::string_view::npos) {
            return pattern == path;
        }
        const auto width = path.size() + 1;
        std::vector<signed char> memo((pattern.size() + 1) * width, -1);
        const auto match = [&](auto &&self, std::size_t p, std::size_t s) -> bool {
            auto &result = memo[p * width + s];
            if (result != -1) {
                return result != 0;
            }
            bool found{false};
            if (p == pattern.size()) {
                found = s == path.size();
            } else if (pattern[p] == '*') {
                auto next = p;
                while (next < pattern.size() && pattern[next] == '*') {
                    ++next;
                }
                const bool globstar = next - p >= 2 && (p == 0 || pattern[p - 1] == '/') &&
                                      (next == pattern.size() || pattern[next] == '/');
                if (globstar && next < pattern.size()) {
                    found = self(self, next + 1, s);
                    for (auto i = s; !found && i < path.size(); ++i) {
                        if (path[i] == '/') {
                            found = self(self, next + 1, i + 1);
                        }
                    }
                } else {
                    found = self(self, next, s);
                    for (auto i = s; !found && i < path.size() && (globstar || path[i] != '/'); ++i) {
                        found = self(self, next, i + 1);
                    }
                }
            } else if (s < path.size()) {
                auto next = p + 1;
                bool same{false};
                if (pattern[p] == '?') {
                    same = path[s] != '/';
                } else if (pattern[p] == '[') {
                    next = bracket(pattern, p, path[s], same);
                    if (next == std::string_view::npos) {
                        next = p + 1;
                        same = path[s] == '[';
                    }
                } else if (pattern[p] == '\\') {
                    if (p + 1 < pattern.size()) {
                        next = p + 2;
                        same = pattern[p + 1] == path[s];
                    }
                } else {
                    same = pattern[p] == path[s];
                }
                found = same && self(self, next, s + 1);
            }
            result = found ? 1 : 0;
            return found;
        };
        return match(match, 0, 0);
    }

    bool IgnoreRules::matchesEntry(
        std::string_view path,
        bool directory,
        const std::vector<Rule> &rules) {
        const auto separator = path.rfind('/');
        const auto name = separator == std::string_view::npos ? path : path.substr(separator + 1);
        bool ignored{false};
        for (const auto &rule : rules) {
            if (rule.directoryOnly && !directory) {
                continue;
            }
            if (matchGlob(rule.pattern, rule.anchored ? path : name)) {
                ignored = !rule.negated;
            }
        }
        return ignored;
    }

    bool IgnoreRules::isIgnored(
        std::string_view path,
        bool directory) const {
        return isIgnored(path, directory, rules);
    }

    bool IgnoreRules::isIgnored(
        std::string_view path,
        bool directory,
        const std::vector<Rule> &rules) {
        while (path.ends_with('/')) {
            path.remove_suffix(1);
        }
        if (path.empty()) {
            return false;
        }
        for (auto separator = path.find('/'); separator != std::string_view::npos;
             separator = path.find('/', separator + 1)) {
            if (matchesEntry(path.substr(0, separator), true, rules)) {
                return true;
            }
        }
        return matchesEntry(path, directory, rules);
    }
}
