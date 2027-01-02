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

module etabli.app.keymap;

import std;
import etabli.app.preferences;
import etabli.ui.key_chord;
import etabli.window_event;

namespace etabli {
    namespace {
        constexpr ShortcutEntry defaults[]{
            {ShortcutContext::DESKTOP,
             ShortcutCommand::SHOW_DESKTOP,
             "show_desktop",
             "etabli_show_desktop",
             KeyChord{KeyCode::tab, {.super = true}}},
#ifdef _WIN32
            {ShortcutContext::DESKTOP,
             ShortcutCommand::SNAP_WINDOW_LEFT,
             "snap_window_left",
             "etabli_snap_window_left",
             KeyChord{KeyCode::left, {.ctrl = true, .alt = true}}},
            {ShortcutContext::DESKTOP,
             ShortcutCommand::SNAP_WINDOW_RIGHT,
             "snap_window_right",
             "etabli_snap_window_right",
             KeyChord{KeyCode::right, {.ctrl = true, .alt = true}}},
            {ShortcutContext::DESKTOP,
             ShortcutCommand::MAXIMIZE_WINDOW,
             "maximize_window",
             "etabli_maximize_window",
             KeyChord{KeyCode::f10, {.alt = true}}},
            {ShortcutContext::DESKTOP,
             ShortcutCommand::MINIMIZE_WINDOW,
             "minimize_window",
             "etabli_minimize_window",
             KeyChord{KeyCode::f9, {.alt = true}}},
            {ShortcutContext::DESKTOP,
             ShortcutCommand::FULLSCREEN_WINDOW,
             "fullscreen_window",
             "etabli_fullscreen_window",
             KeyChord{KeyCode::f11, {.alt = true}}},
#endif
            {ShortcutContext::DESKTOP,
             ShortcutCommand::SCREENSHOT,
             "screenshot_print",
             "etabli_screenshot_print",
             KeyChord{KeyCode::printScreen}},
            {ShortcutContext::DESKTOP,
             ShortcutCommand::SCREENSHOT,
             "screenshot",
             "etabli_screenshot",
             KeyChord{U'S', {.shift = true, .super = true}}},
            {ShortcutContext::APPLICATIONS, ShortcutCommand::LAUNCH, "launch", "etabli_open", KeyChord{KeyCode::enter}},
            {ShortcutContext::FILES, ShortcutCommand::REFRESH, "refresh", "etabli_refresh", KeyChord{KeyCode::f5}},
            {ShortcutContext::FILES,
             ShortcutCommand::TOGGLE_HIDDEN_FILES,
             "toggle_hidden_files",
             "etabli_toggle_hidden_files",
             KeyChord{U'H', {.ctrl = true}}},
            {ShortcutContext::FILES,
             ShortcutCommand::BACK,
             "back",
             "etabli_back",
             KeyChord{KeyCode::left, {.alt = true}}},
            {ShortcutContext::FILES,
             ShortcutCommand::FORWARD,
             "forward",
             "etabli_forward",
             KeyChord{KeyCode::right, {.alt = true}}},
            {ShortcutContext::FILES,
             ShortcutCommand::PARENT,
             "parent",
             "etabli_parent",
             KeyChord{KeyCode::up, {.alt = true}}},
            {ShortcutContext::FILE_SELECTION, ShortcutCommand::OPEN, "open", "etabli_open", KeyChord{KeyCode::enter}},
            {ShortcutContext::FILE_SELECTION,
             ShortcutCommand::OPEN_IN_CURRENT_WINDOW,
             "open_in_current_window",
             "etabli_open_in_current_window",
             ClickChord{{.super = true}}},
            {ShortcutContext::FILE_SELECTION,
             ShortcutCommand::COPY,
             "copy",
             "etabli_copy",
             KeyChord{U'C', {.ctrl = true}}},
            {ShortcutContext::FILE_SELECTION,
             ShortcutCommand::CUT,
             "cut",
             "etabli_cut",
             KeyChord{U'X', {.ctrl = true}}},
            {ShortcutContext::FILE_SELECTION,
             ShortcutCommand::PASTE,
             "paste",
             "etabli_paste",
             KeyChord{U'V', {.ctrl = true}}},
            {ShortcutContext::FILE_SELECTION,
             ShortcutCommand::NEW_FOLDER,
             "new_folder",
             "etabli_new_folder",
             KeyChord{KeyCode::insert}},
            {ShortcutContext::FILE_SELECTION,
             ShortcutCommand::RENAME,
             "rename",
             "etabli_rename",
             KeyChord{KeyCode::f2}},
            {ShortcutContext::FILE_SELECTION,
             ShortcutCommand::TRASH,
             "trash",
             "etabli_trash",
             KeyChord{KeyCode::deleteKey}},
            {ShortcutContext::WINDOWS,
             ShortcutCommand::CLOSE_WINDOW,
             "close_window",
             "etabli_close_window",
             KeyChord{KeyCode::f4, {.alt = true}}},
            {ShortcutContext::CONTROLS,
             ShortcutCommand::ACTIVATE_CONTROL,
             "activate_control",
             "etabli_activate_control",
             KeyChord{KeyCode::enter}},
            {ShortcutContext::NAME_INPUT,
             ShortcutCommand::CONFIRM_NAME,
             "confirm_name",
             "etabli_confirm_name",
             KeyChord{KeyCode::enter}},
            {ShortcutContext::NAME_INPUT,
             ShortcutCommand::CANCEL_NAME,
             "cancel_name",
             "etabli_cancel_name",
             KeyChord{KeyCode::escape}},
            {ShortcutContext::LOCATION_INPUT,
             ShortcutCommand::CONFIRM_LOCATION,
             "confirm_location",
             "etabli_confirm_location",
             KeyChord{KeyCode::enter}},
        };

        std::optional<ShortcutBinding> decodeBinding(
            const std::string &value,
            const ShortcutBinding &defaultBinding) {
            if (std::holds_alternative<ClickChord>(defaultBinding)) {
                if (value.size() == 2 && value[0] == 'm' && value[1] >= 'A' && value[1] <= 'P') {
                    const auto mask = value[1] - 'A';
                    return ClickChord{{bool(mask & 1), bool(mask & 2), bool(mask & 4), bool(mask & 8)}};
                }
            } else if (const auto chord = decodeChord(value)) {
                return *chord;
            }
            return {};
        }

        std::string encodeBinding(const std::optional<ShortcutBinding> &binding) {
            if (!binding) {
                return {};
            }
            if (const auto *click = std::get_if<ClickChord>(&*binding)) {
                return {'m', static_cast<char>('A' + modifierMask(click->modifiers))};
            }
            return encodeChord(std::get<KeyChord>(*binding));
        }

        bool applies(
            ShortcutContext entry,
            ShortcutContext active) {
            return entry == active || (entry == ShortcutContext::FILES && active == ShortcutContext::FILE_SELECTION);
        }

        bool overlaps(
            ShortcutContext left,
            ShortcutContext right) {
            if (applies(left, right) || applies(right, left)) {
                return true;
            }
            if (left == ShortcutContext::DESKTOP || right == ShortcutContext::DESKTOP ||
                left == ShortcutContext::WINDOWS || right == ShortcutContext::WINDOWS) {
                return true;
            }
            if (left == ShortcutContext::CONTROLS || right == ShortcutContext::CONTROLS) {
                const auto other = left == ShortcutContext::CONTROLS ? right : left;
                return other == ShortcutContext::FILES;
            }
            return (left == ShortcutContext::FILES &&
                    (right == ShortcutContext::NAME_INPUT || right == ShortcutContext::LOCATION_INPUT)) ||
                   (right == ShortcutContext::FILES &&
                    (left == ShortcutContext::NAME_INPUT || left == ShortcutContext::LOCATION_INPUT));
        }
    }

    Keymap::Keymap()
        : entries{
              std::begin(defaults),
              std::end(defaults)} {
        try {
            const auto shortcuts = EtabliPreferences{}.getShortcuts();
            for (auto &entry : entries) {
                if (const auto shortcut = shortcuts.find(entry.id); shortcut != shortcuts.end()) {
                    const auto &encoded = shortcut->second;
                    if (encoded.empty()) {
                        entry.binding.reset();
                    } else if (const auto binding = decodeBinding(encoded, entry.defaultBinding)) {
                        entry.binding = binding;
                    }
                }
            }
        } catch (const std::exception &) {
        }
    }

    Keymap &Keymap::instance() {
        static Keymap keymap;
        return keymap;
    }

    ShortcutCommand Keymap::match(
        ShortcutContext context,
        const Key &key) const {
        auto input = key;
        if (input.code == KeyCode::keypadEnter) {
            input.code = KeyCode::enter;
        }
        for (const auto &entry : entries) {
            if (entry.binding && applies(entry.context, context)) {
                if (const auto *chord = std::get_if<KeyChord>(&*entry.binding); chord && chord->matches(input)) {
                    return entry.command;
                }
            }
        }
        return ShortcutCommand::NONE;
    }

    ShortcutCommand Keymap::matchClick(
        ShortcutContext context,
        const KeyModifiers &modifiers) const {
        for (const auto &entry : entries) {
            if (entry.binding && applies(entry.context, context)) {
                if (const auto *click = std::get_if<ClickChord>(&*entry.binding);
                    click && modifierMask(click->modifiers) == modifierMask(modifiers)) {
                    return entry.command;
                }
            }
        }
        return ShortcutCommand::NONE;
    }

    ShortcutUpdate Keymap::setBinding(
        std::size_t index,
        std::optional<ShortcutBinding> binding) {
        const auto &selected = entries.at(index);
        if (binding) {
            for (const auto &entry : entries) {
                if (&entry != &selected && entry.binding && overlaps(entry.context, selected.context) &&
                    encodeBinding(entry.binding) == encodeBinding(binding)) {
                    return ShortcutUpdate::CONFLICT;
                }
            }
        }
        auto updated = entries;
        updated[index].binding = binding;
        return save(std::move(updated)) ? ShortcutUpdate::SAVED : ShortcutUpdate::SAVE_FAILED;
    }

    bool Keymap::reset() { return save({std::begin(defaults), std::end(defaults)}); }

    bool Keymap::save(std::vector<ShortcutEntry> updated) {
        try {
            std::map<std::string, std::string> shortcuts;
            for (const auto &entry : updated) {
                shortcuts.emplace(entry.id, encodeBinding(entry.binding));
            }
            EtabliPreferences{}.setShortcuts(shortcuts);
            entries = std::move(updated);
            return true;
        } catch (const std::exception &) {
            return false;
        }
    }
}
