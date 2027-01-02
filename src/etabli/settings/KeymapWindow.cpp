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

module etabli.app.keymap_window;

import std;
import etabli.app.events;
import etabli.app.keymap;
import etabli.app.settings_window;
import etabli.ui.form_window;
import etabli.app.theme;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.drop_down_list;
import etabli.ui.event;
import etabli.ui.key_chord;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.window_event;

namespace etabli {
    namespace {
        constexpr std::array groups{
            std::pair{ShortcutContext::DESKTOP, "etabli_keymap_desktop"},
            std::pair{ShortcutContext::APPLICATIONS, "etabli_applications"},
            std::pair{ShortcutContext::FILES, "etabli_keymap_files"},
            std::pair{ShortcutContext::FILE_SELECTION, "etabli_keymap_selection"},
            std::pair{ShortcutContext::WINDOWS, "etabli_keymap_windows"},
            std::pair{ShortcutContext::CONTROLS, "etabli_keymap_controls"},
            std::pair{ShortcutContext::NAME_INPUT, "etabli_keymap_name_input"},
            std::pair{ShortcutContext::LOCATION_INPUT, "etabli_keymap_location_input"},
        };

        std::string bindingLabel(const ShortcutBinding &binding) {
            if (const auto *chord = std::get_if<KeyChord>(&binding)) {
                return chord->shortcut();
            }
            const auto &modifiers = std::get<ClickChord>(binding).modifiers;
            std::string label;
            if (modifiers.ctrl) {
                label += "Ctrl+";
            }
            if (modifiers.shift) {
                label += "Shift+";
            }
            if (modifiers.alt) {
                label += "Alt+";
            }
            if (modifiers.super) {
                label += "Super+";
            }
            label += _T("etabli_keymap_click");
            return label;
        }
    }

    KeymapWindow::KeymapWindow(
        Rect workspace,
        Rect rect,
        std::string selection,
        const theme::Theme &appearance)
        : SettingsWindow{
              _T("etabli_keymap"),
              workspace,
              rect,
              appearance.getKeymapMinimumHeight(),
              appearance},
          restoredSelection{std::move(selection)} {}

    void KeymapWindow::onAttach() {
        SettingsWindow::onAttach();
        auto &content = getForm();
        const auto field = "height=" + std::to_string(appearance.getSettingsFieldHeight());
        std::vector<std::string> labels;
        for (const auto &group : groups) {
            labels.push_back(_T(group.second));
        }

        const auto entries = Keymap::instance().getEntries();
        const auto restored = std::ranges::find_if(entries, [this](const auto &entry) {
            return entry.id == restoredSelection;
        });
        auto group = groups.begin();
        if (restored != entries.end()) {
            group = std::ranges::find_if(groups, [restored](const auto &item) {
                return item.first == restored->context;
            });
        }
        content.create<ui::Text>(ui::Alignment::TOP, _T("etabli_keymap_context"));
        contexts = content.create<ui::DropDownList>(
            field,
            ui::Alignment::TOP,
            labels,
            static_cast<int>(group - groups.begin()));
        content.create<ui::Text>(ui::Alignment::TOP, _T("etabli_keymap_command"));
        bindings = content.create<ui::DropDownList>(field, ui::Alignment::TOP);
        current = content.create<ui::Text>(ui::Alignment::TOP);
        const auto record = content.create<ui::Button>(field, ui::Alignment::TOP);
        record->create<ui::Text>(ui::Alignment::CENTER, _T("etabli_keymap_record"));
        const auto clear = content.create<ui::Button>(field, ui::Alignment::TOP);
        clear->create<ui::Text>(ui::Alignment::CENTER, _T("etabli_keymap_clear"));
        const auto reset = content.create<ui::Button>(field, ui::Alignment::TOP);
        reset->create<ui::Text>(ui::Alignment::CENTER, _T("etabli_keymap_reset"));
        status = content.create<ui::Text>(ui::Alignment::TOP);

        showBindings();
        restoredSelection.clear();
        subscribe(ui::UIEvent::OnSelectItem, contexts->id, [this](const auto &) { showBindings(); });
        subscribe(ui::UIEvent::OnSelectItem, bindings->id, [this](const auto &) { showCurrent(); });
        const auto connect = [this](const ui::Button &button, auto action) {
            subscribe(ui::UIEvent::OnClick, button.id, [action](const auto &) { action(); });
        };
        connect(*record, [this] {
            if (captureIndex) {
                showCurrent();
            } else if ((captureIndex = selectedBinding())) {
                const auto &entry = Keymap::instance().getEntries()[*captureIndex];
                status->setText(
                    std::holds_alternative<ClickChord>(entry.defaultBinding) ? _T("etabli_keymap_capture_click")
                                                                             : _T("etabli_keymap_capture"));
            }
        });
        connect(*clear, [this] {
            if (const auto index = selectedBinding()) {
                const auto result = Keymap::instance().setBinding(*index, {});
                showCurrent();
                if (result == ShortcutUpdate::SAVE_FAILED) {
                    ctx().events.push(
                        SHOW_ERROR_DIALOG,
                        {_T("etabli_keymap"), _T("etabli_keymap_save_failed"), weak_from_this()});
                }
            }
        });
        connect(*reset, [this] {
            const auto saved = Keymap::instance().reset();
            showCurrent();
            if (!saved) {
                ctx().events.push(
                    SHOW_ERROR_DIALOG,
                    {_T("etabli_keymap"), _T("etabli_keymap_save_failed"), weak_from_this()});
            }
        });
    }

    void KeymapWindow::onLostFocus() {
        SettingsWindow::onLostFocus();
        captureIndex.reset();
        if (status) {
            status->setText({});
        }
    }

    void KeymapWindow::showBindings() {
        visibleBindings.clear();
        std::vector<std::string> labels;
        std::string selected;
        const auto group = contexts->getSelectedIndex();
        if (group >= 0 && static_cast<std::size_t>(group) < groups.size()) {
            const auto entries = Keymap::instance().getEntries();
            for (std::size_t index = 0; index < entries.size(); ++index) {
                const auto &entry = entries[index];
                if (entry.context == groups[group].first) {
                    visibleBindings.push_back(index);
                    labels.push_back(std::format("{} ({})", _T(entry.label), bindingLabel(entry.defaultBinding)));
                    if (entry.id == restoredSelection) {
                        selected = labels.back();
                    }
                }
            }
        }
        if (selected.empty() && !labels.empty()) {
            selected = labels.front();
        }
        bindings->setItems(labels, selected);
        showCurrent();
    }

    std::optional<std::size_t> KeymapWindow::selectedBinding() const {
        const auto index = bindings->getSelectedIndex();
        if (index >= 0 && static_cast<std::size_t>(index) < visibleBindings.size()) {
            return visibleBindings[index];
        }
        return {};
    }

    std::string KeymapWindow::getSelection() const {
        if (const auto index = selectedBinding()) {
            return Keymap::instance().getEntries()[*index].id;
        }
        return {};
    }

    void KeymapWindow::showCurrent() {
        captureIndex.reset();
        status->setText({});
        if (const auto index = selectedBinding()) {
            const auto &binding = Keymap::instance().getEntries()[*index].binding;
            current->setText(binding ? bindingLabel(*binding) : _T("etabli_keymap_unassigned"));
        } else {
            current->setText({});
        }
    }

    bool KeymapWindow::capture(const Key &key) {
        if (!captureIndex || !hasWindowFocus()) {
            return false;
        }
        auto input = key;
        if (input.code == KeyCode::keypadEnter) {
            input.code = KeyCode::enter;
        }
        constexpr auto spaceKey = static_cast<KeyCode>(57);
        const auto &entry = Keymap::instance().getEntries()[*captureIndex];
        std::optional<ShortcutBinding> binding;
        if (std::holds_alternative<ClickChord>(entry.defaultBinding)) {
            if (input.code != spaceKey) {
                return true;
            }
            binding = ClickChord{input.modifiers};
        } else if (const auto chord = KeyChord::fromInput(input)) {
            binding = *chord;
        }
        if (binding) {
            switch (Keymap::instance().setBinding(*captureIndex, binding)) {
            case ShortcutUpdate::SAVED:
                showCurrent();
                break;
            case ShortcutUpdate::CONFLICT:
                showCurrent();
                ctx().events.push(
                    SHOW_ERROR_DIALOG,
                    {_T("etabli_keymap"), _T("etabli_keymap_conflict"), weak_from_this()});
                break;
            case ShortcutUpdate::SAVE_FAILED:
                showCurrent();
                ctx().events.push(
                    SHOW_ERROR_DIALOG,
                    {_T("etabli_keymap"), _T("etabli_keymap_save_failed"), weak_from_this()});
                break;
            }
        } else {
            showCurrent();
            ctx().events.push(SHOW_ERROR_DIALOG, {_T("etabli_keymap"), _T("etabli_keymap_invalid"), weak_from_this()});
        }
        return true;
    }
}
