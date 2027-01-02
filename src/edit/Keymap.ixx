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

export module etabli.edit.keymap;

import std;
import etabli.ui.key_chord;
import etabli.event_subscriptions;
import etabli.native_window;
import etabli.types;
import etabli.window_event;

export namespace etabli::edit {
    enum class ShortcutContext {
        GLOBAL,
        SOURCE,
        LOG,
        SOURCE_SEARCH,
        SEARCH_DIALOG,
        TAB_NAVIGATION,
    };

    enum class ShortcutCommand {
        NONE,
        QUIT,
        TOGGLE_BOTTOM_PANEL,
        RUN_PROJECT,
        DEBUG_PROJECT,
        BUILD_PROJECT,
        UNDO,
        SELECT_ALL,
        COPY,
        CUT,
        PASTE,
        REDO,
        DUPLICATE_DOWN,
        DUPLICATE_UP,
        MOVE_UP,
        MOVE_DOWN,
        INSERT_LINE_ABOVE,
        TOGGLE_COMMENT,
        COMPLETE,
        SIGNATURE,
        DEFINITION,
        REFERENCES,
        RENAME,
        FORMAT,
        DOCUMENT_SYMBOLS,
        WORKSPACE_SYMBOLS,
        DISMISS,
        LEFT,
        RIGHT,
        UP,
        DOWN,
        PAGE_UP,
        PAGE_DOWN,
        PREVIOUS_TAB,
        NEXT_TAB,
        HOME,
        END,
        ENTER,
        TAB,
        BACKSPACE,
        DELETE,
        FIND_SOURCE,
        REPLACE_SOURCE,
        SAVE_SOURCE,
        CLOSE_ACTIVE_SOURCE,
        SEARCH_TEXT,
        SEARCH_SYMBOLS,
        SEARCH_FILES,
    };

    struct ShortcutEntry {
        ShortcutContext context;
        ShortcutCommand command;
        std::string id;
        std::string labelKey;
        KeyChord defaultChord;
        std::optional<KeyChord> chord;
    };

    struct KeymapBinding {
        std::function<void()> action;
        std::string labelKey;
        ShortcutCommand command;

        std::string shortcut() const;
    };

    enum class KeymapUpdate {
        SAVED,
        CONFLICT,
        SAVE_FAILED,
    };

    struct Keymap {
        static ShortcutCommand match(
            ShortcutContext context,
            const Key &key,
            Key *original = nullptr);

        static std::span<const ShortcutEntry> getEntries();
        static KeymapUpdate setChord(
            std::size_t index,
            std::optional<KeyChord> chord);
        static bool reset();

        KeymapBinding QUIT;
        KeymapBinding TOGGLE_BOTTOM_PANEL;
        KeymapBinding RUN_PROJECT;
        KeymapBinding DEBUG_PROJECT;
        KeymapBinding BUILD_PROJECT;
        KeymapBinding SAVE_SOURCE;
        KeymapBinding UNDO;
        KeymapBinding FIND_SOURCE;
        KeymapBinding SEARCH_TEXT;
        KeymapBinding SEARCH_SYMBOLS;
        KeymapBinding SEARCH_FILES;
        KeymapBinding REPLACE_SOURCE;
        KeymapBinding CLOSE_ACTIVE_SOURCE;

        Keymap(
            unique_id windowId,
            std::function<void()> requestQuit);
    };

    class KeymapManager {
    public:
        KeymapManager(
            NativeWindow &window,
            std::function<void()> requestQuit);

        void captureShortcut(std::function<bool(const Key &)> handler);

        const Keymap &getKeyMap() const { return keymap; }

    private:
        Keymap keymap;
        std::unordered_set<KeyCode> pressedKeys;
        std::unordered_set<KeyCode> capturedKeys;
        std::function<bool(const Key &)> capture;
        EventSubscriptions subscriptions;

        const KeymapBinding *bindingFor(ShortcutCommand command) const;
        void activate(
            const KeymapBinding &binding,
            const Key &key);
    };
}
