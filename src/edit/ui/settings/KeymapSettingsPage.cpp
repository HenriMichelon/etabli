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

module etabli.edit.ui.settings.keymap;

import std;
import etabli.ui.key_chord;
import etabli.edit.keymap;
import etabli.edit.ui.theme;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.drop_down_list;
import etabli.ui.event;
import etabli.ui.text;
import etabli.window_event;

namespace etabli::edit {
    namespace {
        constexpr std::array groups{
            std::pair{ShortcutContext::GLOBAL, "keymap_context_global"},
            std::pair{ShortcutContext::SOURCE, "keymap_context_source"},
            std::pair{ShortcutContext::LOG, "keymap_context_log"},
            std::pair{ShortcutContext::SOURCE_SEARCH, "keymap_context_source_search"},
            std::pair{ShortcutContext::SEARCH_DIALOG, "keymap_context_search_dialog"},
            std::pair{ShortcutContext::TAB_NAVIGATION, "keymap_context_tab_navigation"},
        };
    }

    KeymapSettingsPage::KeymapSettingsPage(KeymapManager &keymap) : keymap{keymap} {}

    void KeymapSettingsPage::onAttach() {
        const auto field = "height=" + std::to_string(Theme::SETTINGS_FIELD_HEIGHT);
        std::vector<std::string> labels;
        for (const auto &group : groups) {
            labels.push_back(_T(group.second));
        }
        create<ui::Text>(ui::Alignment::TOP, _T("keymap_context"));
        contexts = create<ui::DropDownList>(field, ui::Alignment::TOP, labels, 0);
        create<ui::Text>(ui::Alignment::TOP, _T("keymap_binding"));
        bindings = create<ui::DropDownList>(field, ui::Alignment::TOP);
        current = create<ui::Text>(ui::Alignment::TOP);
        const auto record = create<ui::Button>(field, ui::Alignment::TOP);
        record->create<ui::Text>(ui::Alignment::CENTER, _T("keymap_record"));
        const auto clear = create<ui::Button>(field, ui::Alignment::TOP);
        clear->create<ui::Text>(ui::Alignment::CENTER, _T("keymap_clear"));
        const auto reset = create<ui::Button>(field, ui::Alignment::TOP);
        reset->create<ui::Text>(ui::Alignment::CENTER, _T("keymap_reset"));
        status = create<ui::Text>(ui::Alignment::TOP);

        subscribe(ui::UIEvent::OnSelectItem, contexts->id, [this](const auto &) { showBindings(); });
        subscribe(ui::UIEvent::OnSelectItem, bindings->id, [this](const auto &) { showCurrent(); });
        subscribe(ui::UIEvent::OnClick, record->id, [this](const auto &) {
            if (captureIndex) {
                showCurrent();
                return;
            }
            captureIndex = selectedBinding();
            if (captureIndex) {
                status->setText(_T("keymap_capture"));
                keymap.captureShortcut([page = weak_from_this()](const Key &key) {
                    const auto target = std::static_pointer_cast<KeymapSettingsPage>(page.lock());
                    return target && target->isVisible() && target->onCapturedKey(key);
                });
            }
        });
        subscribe(ui::UIEvent::OnClick, clear->id, [this](const auto &) {
            if (const auto index = selectedBinding()) {
                const auto saved = Keymap::setChord(*index, {});
                showCurrent();
                if (saved != KeymapUpdate::SAVED) {
                    status->setText(_T("keymap_save_failed"));
                }
            }
        });
        subscribe(ui::UIEvent::OnClick, reset->id, [this](const auto &) {
            const auto saved = Keymap::reset();
            showCurrent();
            if (!saved) {
                status->setText(_T("keymap_save_failed"));
            }
        });
        showBindings();
    }

    void KeymapSettingsPage::onHide() {
        captureIndex.reset();
        if (status) {
            status->setText({});
        }
    }

    void KeymapSettingsPage::showBindings() {
        visibleBindings.clear();
        std::vector<std::string> labels;
        const auto group = contexts->getSelectedIndex();
        if (group >= 0 && static_cast<std::size_t>(group) < groups.size()) {
            const auto entries = Keymap::getEntries();
            for (std::size_t index = 0; index < entries.size(); ++index) {
                const auto &entry = entries[index];
                if (entry.context == groups[group].first) {
                    visibleBindings.push_back(index);
                    labels.push_back(_T(entry.labelKey) + " (" + entry.defaultChord.shortcut() + ")");
                }
            }
        }
        bindings->setItems(labels, labels.empty() ? std::string{} : labels.front());
        showCurrent();
    }

    std::optional<std::size_t> KeymapSettingsPage::selectedBinding() const {
        const auto index = bindings->getSelectedIndex();
        if (index >= 0 && static_cast<std::size_t>(index) < visibleBindings.size()) {
            return visibleBindings[index];
        }
        return {};
    }

    void KeymapSettingsPage::showCurrent() {
        captureIndex.reset();
        status->setText({});
        if (const auto index = selectedBinding()) {
            const auto &chord = Keymap::getEntries()[*index].chord;
            current->setText(_T("keymap_current") + " " + (chord ? chord->shortcut() : _T("keymap_unassigned")));
        } else {
            current->setText({});
        }
    }

    bool KeymapSettingsPage::onCapturedKey(const Key &key) {
        if (!captureIndex) {
            return false;
        }
        if (const auto chord = KeyChord::fromInput(key)) {
            switch (Keymap::setChord(*captureIndex, chord)) {
            case KeymapUpdate::SAVED:
                showCurrent();
                break;
            case KeymapUpdate::CONFLICT:
                status->setText(_T("keymap_conflict"));
                break;
            case KeymapUpdate::SAVE_FAILED:
                status->setText(_T("keymap_save_failed"));
                break;
            }
        } else {
            status->setText(_T("keymap_capture_modifier"));
        }
        return true;
    }
}
