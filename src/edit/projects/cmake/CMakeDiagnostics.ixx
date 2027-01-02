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
