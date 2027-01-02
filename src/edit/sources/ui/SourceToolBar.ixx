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

export module etabli.edit.sources.source_tool_bar;

import std;
import etabli.edit.context;
import etabli.edit.events;
import etabli.edit.keymap;
import etabli.edit.sources.actions;
import etabli.edit.ui.theme;
import etabli.edit.ui.widgets;
import etabli.event_subscriptions;
import etabli.locale;
import etabli.native_window;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.event;
import etabli.ui.tooltip;
import etabli.ui.core;

export namespace etabli::edit {
    class SourceToolBar {
    public:
        SourceToolBar(
            ui::Widget &parent,
            Context &context,
            const Theme &theme) {
            const Widgets widgets{theme};
            bar = widgets.addPanelToolbar(parent, true);
            bar->setVisible(false);

            const auto save = widgets.addIconButton(*bar, "save.svg", ui::Alignment::LEFTCENTER);
            save->setEnabled(false);

            const auto &saveBinding = context.keymap.getKeyMap().SAVE_SOURCE;
            context.tooltipManager.add(
                save,
                [binding = saveBinding] {
                    const auto shortcut = binding.shortcut();
                    const auto label = _T(binding.labelKey);
                    return shortcut.empty() ? label : label + " (" + shortcut + ")";
                },
                true);
            subscriptions.subscribe(ui::UIEvent::OnClick, save->id, [action = saveBinding.action](const auto &) {
                action();
            });
            subscriptions.subscribe(SAVE_AVAILABILITY_CHANGED, [save, id = context.window.id](const auto &event) {
                if (event.windowId == id) {
                    save->setEnabled(event.payload);
                }
            });

            const auto undo = widgets.addIconButton(*bar, "undo.svg", ui::Alignment::LEFTCENTER);
            undo->setEnabled(false);

            const auto &binding = context.keymap.getKeyMap().UNDO;
            context.tooltipManager.add(
                undo,
                [binding = binding] {
                    const auto shortcut = binding.shortcut();
                    const auto label = _T(binding.labelKey);
                    return shortcut.empty() ? label : label + " (" + shortcut + ")";
                },
                true);
            subscriptions.subscribe(ui::UIEvent::OnClick, undo->id, [action = binding.action](const auto &) {
                action();
            });
            subscriptions.subscribe(UNDO_AVAILABILITY_CHANGED, [undo, id = context.window.id](const auto &event) {
                if (event.windowId == id) {
                    undo->setEnabled(event.payload);
                }
            });

            const auto find = widgets.addIconButton(*bar, "search-text.svg", ui::Alignment::LEFTCENTER);
            const auto &findBinding = context.keymap.getKeyMap().FIND_SOURCE;
            context.tooltipManager.add(
                find,
                [binding = findBinding] {
                    const auto shortcut = binding.shortcut();
                    const auto label = _T(binding.labelKey);
                    return shortcut.empty() ? label : label + " (" + shortcut + ")";
                },
                true);
            subscriptions.subscribe(ui::UIEvent::OnClick, find->id, [action = findBinding.action](const auto &) {
                action();
            });

            bar->skipInvisibleChildren(true);
            const auto actions = getSourceActions();
            for (const auto &action : actions) {
                const auto button = widgets.addIconButton(*bar, action.icon, ui::Alignment::LEFTCENTER);
                button->setVisible(false);
                context.tooltipManager.add(button, _T(action.labelKey), true);
                subscriptions.subscribe(
                    ui::UIEvent::OnClick,
                    button->id,
                    [this, button, run = action.run, windowId = context.window.id](const auto &) {
                        if (sourcePath && button->isVisible()) {
                            run(windowId, *sourcePath);
                        }
                    });
                actionButtons.push_back(button);
            }
        }

        void setVisible(bool visible) { bar->setVisible(visible); }

        void setSource(const std::optional<std::filesystem::path> &path) {
            sourcePath = path;
            auto extension = path ? path->extension().string() : std::string{};
            std::ranges::transform(extension, extension.begin(), [](const char character) {
                return character >= 'A' && character <= 'Z' ? static_cast<char>(character - 'A' + 'a') : character;
            });
            const auto actions = getSourceActions();
            for (std::size_t index = 0; index < actions.size(); ++index) {
                actionButtons[index]->setVisible(std::ranges::contains(actions[index].extensions, extension));
            }
        }

    private:
        std::shared_ptr<ui::Widget> bar;
        std::optional<std::filesystem::path> sourcePath;
        std::vector<std::shared_ptr<ui::Button>> actionButtons;
        EventSubscriptions subscriptions;
    };
}
