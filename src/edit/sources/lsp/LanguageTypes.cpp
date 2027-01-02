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

module etabli.edit.sources.lsp_types;

namespace etabli::edit {
    bool LanguageServerDescription::matches(const std::string &fileName) const {
        const auto dot = fileName.find_last_of('.');
        if ((dot == std::string::npos) || ((dot + 1) >= fileName.size())) {
            return false;
        }
        auto extension = fileName.substr(dot + 1);
        std::ranges::transform(extension, extension.begin(), [](const unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
        return std::ranges::find(fileExtensions, extension) != fileExtensions.end();
    }

    std::string symbolKindLabel(const SymbolKind kind) {
        static const auto labels = std::map<SymbolKind, std::string>{
            {SymbolKind::FILE, "file"},
            {SymbolKind::MODULE, "module"},
            {SymbolKind::NAMESPACE, "namespace"},
            {SymbolKind::PACKAGE, "package"},
            {SymbolKind::CLASS, "class"},
            {SymbolKind::METHOD, "method"},
            {SymbolKind::PROPERTY, "property"},
            {SymbolKind::FIELD, "field"},
            {SymbolKind::CONSTRUCTOR, "constructor"},
            {SymbolKind::ENUM, "enum"},
            {SymbolKind::INTERFACE, "interface"},
            {SymbolKind::FUNCTION, "function"},
            {SymbolKind::VARIABLE, "variable"},
            {SymbolKind::CONSTANT, "constant"},
            {SymbolKind::STRING, "string"},
            {SymbolKind::NUMBER, "number"},
            {SymbolKind::BOOLEAN, "boolean"},
            {SymbolKind::ARRAY, "array"},
            {SymbolKind::OBJECT, "object"},
            {SymbolKind::KEY, "key"},
            {SymbolKind::NULL_VALUE, "null"},
            {SymbolKind::ENUM_MEMBER, "enum member"},
            {SymbolKind::STRUCT, "struct"},
            {SymbolKind::EVENT, "event"},
            {SymbolKind::OPERATOR, "operator"},
            {SymbolKind::TYPE_PARAMETER, "type parameter"},
        };
        const auto label = labels.find(kind);
        return label == labels.end() ? std::string{} : label->second;
    }

}
