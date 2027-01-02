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

export module etabli.edit.sources.syntax_xml;

import std;
import etabli.edit.sources.syntax;
import etabli.edit.sources.syntax_markup;

export namespace etabli::edit {

    class XmlSyntaxHighlighter : public MarkupSyntaxHighlighter {
    public:
        const std::string &getLanguage() const override { return language; }

        const std::vector<std::string> &getFileExtensions() const override { return extensions; }

        const BlockComment &getBlockComment() const override { return blockComment; }

    private:
        const std::string language{"XML"};
        const std::vector<std::string> extensions{
            "xml", "xsd", "xsl", "xslt", "xaml", "resx", "rss", "atom", "plist", "csproj", "vcxproj"};
        const BlockComment blockComment{"<!--", "-->"};
    };

}
