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

module etabli.edit.sources.indentation_defaults;
import etabli.edit.sources.indentations;

import std;
import etabli.edit.sources.indentation;
import etabli.edit.sources.indentation_cmake;
import etabli.edit.sources.indentation_cpp;
import etabli.edit.sources.indentation_dart;
import etabli.edit.sources.indentation_go;
import etabli.edit.sources.indentation_go_mod;
import etabli.edit.sources.indentation_json;
import etabli.edit.sources.indentation_lua;
import etabli.edit.sources.indentation_postgre_sql;
import etabli.edit.sources.indentation_python;
import etabli.edit.sources.indentation_slang;
import etabli.edit.sources.indentation_yaml;

namespace etabli::edit {

    void registerDefaultIndentations() {
        [[maybe_unused]] static const auto registered = [] {
            Indentations::add(std::make_shared<CMakeIndentationRules>());
            Indentations::add(std::make_shared<CppIndentationRules>());
            Indentations::add(std::make_shared<DartIndentationRules>());
            Indentations::add(std::make_shared<GoIndentationRules>());
            Indentations::add(std::make_shared<GoModIndentationRules>());
            Indentations::add(std::make_shared<JsonIndentationRules>());
            Indentations::add(std::make_shared<YamlIndentationRules>());
            Indentations::add(std::make_shared<LuaIndentationRules>());
            Indentations::add(std::make_shared<PythonIndentationRules>());
            Indentations::add(std::make_shared<SlangIndentationRules>());
            Indentations::add(std::make_shared<PostgreSqlIndentationRules>());
            return true;
        }();
    }

}
