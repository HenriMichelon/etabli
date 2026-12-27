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
