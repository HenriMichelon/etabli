export module etabli.edit.projects.cmake.diagnostics;

import std;
import etabli.edit.sources.lsp_types;
import etabli.log;

export namespace etabli::edit {
    struct CMakeDiagnostic {
        LogLevel level;
        SymbolLocation location;
    };

    std::optional<CMakeDiagnostic> parseCMakeDiagnostic(
        const std::string &line,
        const std::filesystem::path &sourceDirectory,
        const std::filesystem::path &buildDirectory,
        bool configuring);
}
