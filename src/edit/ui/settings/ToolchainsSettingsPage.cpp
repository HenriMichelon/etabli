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

module etabli.edit.ui.settings.toolchains;
import std;
import etabli.edit.project_preferences;
import etabli.edit.projects.cmake.build_config;
import etabli.edit.ui.theme;
import etabli.edit.ui.widgets;
import etabli.json;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.edit.preferences;
import etabli.ui.dialog;
import etabli.ui.drop_down_list;
import etabli.ui.event;
import etabli.ui.text;
import etabli.ui.text_edit;
import etabli.window_event;

namespace etabli::edit {
    ToolchainsSettingsPage::ToolchainsSettingsPage(
        CMakeToolchain toolchain,
        std::function<bool(const CMakeToolchain &)> apply)
        : toolchain{std::move(toolchain)},
          apply{std::move(apply)} {}

    void ToolchainsSettingsPage::onAttach() {
        const Theme theme;
        const Widgets widgets{theme};
        const auto generatorRow = widgets.addSettingsRow(*this, _T("settings_toolchain_generator"));
        const auto generator = generatorRow->create<ui::DropDownList>(ui::Alignment::FILL);
        auto generators = BuildConfig::GENERATORS;
        if (!std::ranges::contains(generators, toolchain.generator)) {
            generators.push_back(toolchain.generator);
        }
        generator->setItems(generators, toolchain.generator);

        const auto addCompiler = [this, &widgets](const std::string &label, const std::string &compiler) {
            const auto row = widgets.addSettingsRow(*this, label);
            const auto browse = widgets.addIconButton(*row, "folder.svg", ui::Alignment::RIGHT);
            const auto field = row->create<ui::TextEdit>(ui::Alignment::FILL, compiler);
            return std::pair{field, browse};
        };
        const auto cLabel = _T("settings_toolchain_c_compiler");
        const auto cxxLabel = _T("settings_toolchain_cxx_compiler");
        const auto [cCompiler, cBrowse] = addCompiler(cLabel, toolchain.cCompiler);
        const auto [cxxCompiler, cxxBrowse] = addCompiler(cxxLabel, toolchain.cxxCompiler);
        const auto updateCompilerControls = [generator, cCompiler, cBrowse, cxxCompiler, cxxBrowse] {
            const auto useCompilerPaths = !generator->getSelectedItem().starts_with("Visual Studio ");
            cCompiler->setEnabled(useCompilerPaths);
            cBrowse->setEnabled(useCompilerPaths);
            cxxCompiler->setEnabled(useCompilerPaths);
            cxxBrowse->setEnabled(useCompilerPaths);
        };
        updateCompilerControls();
        auto variables = JsonDocument::parse("{}");
        for (const auto &[name, value] : toolchain.environment) {
            variables.getRoot().set(name, value);
        }
        const auto environmentRow = widgets.addSettingsRow(*this, _T("settings_toolchain_environment"));
        const auto environment = environmentRow->create<ui::TextEdit>(ui::Alignment::FILL, variables.dump(-1));
        const auto status = create<ui::Text>(ui::Alignment::TOP, "");
        const auto save = [this, generator, cCompiler, cxxCompiler, environment, status] {
            CMakeToolchain selected{cCompiler->getText(), cxxCompiler->getText(), generator->getSelectedItem(), {}};
            const auto text = environment->getText();
            const auto document = JsonDocument::tryParse(
                text.find_first_not_of(" \t\r\n") == std::string::npos ? "{}" : text);
            if (!document || !document->getRoot().isObject()) {
                status->setText(_T("settings_toolchain_environment_invalid"));
                return;
            }
            const auto values = document->getRoot();
            for (const auto &name : values.getKeys()) {
                const auto value = values[name];
                const auto variableValue = value.getString();
                if (name.empty() ||
                    name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ_") == 0 ||
                    name.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_") !=
                        std::string::npos ||
                    !value.isString() || variableValue.find('\0') != std::string::npos) {
                    status->setText(_T("settings_toolchain_environment_invalid"));
                    return;
                }
                selected.environment.emplace(name, variableValue);
            }
            if (selected.generator.empty() ||
                (!selected.generator.starts_with("Visual Studio ") &&
                 (selected.cCompiler.find_first_not_of(" \t\r\n") == std::string::npos ||
                  selected.cxxCompiler.find_first_not_of(" \t\r\n") == std::string::npos))) {
                status->setText(_T("settings_toolchain_missing"));
                return;
            }
            if (!apply(selected)) {
                status->setText(_T("settings_toolchain_unavailable"));
                return;
            }
            toolchain = selected;
            status->setText("");
        };
        subscribe(ui::UIEvent::OnSelectItem, generator->id, [updateCompilerControls, save](const auto &) {
            updateCompilerControls();
            save();
        });

        const auto connectCompiler = [this, &save](
                                         const std::shared_ptr<ui::TextEdit> &field,
                                         const std::shared_ptr<ui::Button> &browse,
                                         const std::string &label) {
            subscribe(ui::UIEvent::OnLostFocus, field->id, [save](const auto &) { save(); });
            subscribe(ui::UIEvent::OnKeyDown, field->id, [save](const auto &event) {
                if (event.payload.key == KeyCode::enter || event.payload.key == KeyCode::keypadEnter) {
                    save();
                }
            });
            subscribe(ui::UIEvent::OnClick, browse->id, [this, field, label, save](const auto &) {
                ui::OpenFileDialog::openFile(
                    getWindow(),
                    {.viewPreferences = Preferences{}.getFileChooserStore()},
                    [owner = weak_from_this(), field, save](const std::string &path) {
                        if (const auto page = owner.lock(); page && !path.empty()) {
                            field->setText(path);
                            field->setCaretAtEnd();
                            save();
                        }
                    },
                    {},
                    field->getText(),
                    label);
            });
        };
        subscribe(ui::UIEvent::OnLostFocus, environment->id, [save](const auto &) { save(); });
        subscribe(ui::UIEvent::OnKeyDown, environment->id, [save](const auto &event) {
            if (event.payload.key == KeyCode::enter || event.payload.key == KeyCode::keypadEnter) {
                save();
            }
        });
        connectCompiler(cCompiler, cBrowse, cLabel);
        connectCompiler(cxxCompiler, cxxBrowse, cxxLabel);
    }
}
