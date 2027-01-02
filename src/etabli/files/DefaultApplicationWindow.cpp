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

module etabli.app.default_application_window;

import std;
import vireo;
import etabli.app.file_operations;
import etabli.app.settings_window;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.log;
import etabli.resources.image;
import etabli.resources.image_manager;
import etabli.resources.unique;
import etabli.ui.alignment;
import etabli.ui.arrow;
import etabli.ui.button;
import etabli.ui.confirm_dialog;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.form_window;
import etabli.ui.icon_image;
import etabli.ui.icon_svg;
import etabli.ui.modal_dialog;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.ui.text_edit;
import etabli.ui.tree_view;
import etabli.utils;
import etabli.window_event;

namespace etabli {
    namespace {
        Rect initialRect(
            const theme::Theme &appearance,
            const std::optional<WindowState> &state) {
            if (!state) {
                return appearance.getDefaultApplicationInitialRect();
            }
            auto rect = state->rect;
            const auto minimum = appearance.getDefaultApplicationMinimumSize();
            rect.width = std::max(rect.width, minimum.width);
            rect.height = std::max(rect.height, minimum.height);
            return rect;
        }
    }

    const WindowStateKey DefaultApplicationWindow::STATE_KEY{"default_application", ""};

    DefaultApplicationWindow::DefaultApplicationWindow(
        std::string filename,
        FileAssociations associations,
        Rect workspace,
        const theme::Theme &appearance,
        const WindowStateStore &windowStates,
        std::optional<WindowState> state)
        : SettingsWindow{
              _T("etabli_default_application_title"),
              workspace,
              initialRect(
                  appearance,
                  state),
              appearance.getDefaultApplicationMinimumSize().height,
              appearance},
          filename{std::move(filename)},
          associations{std::move(associations)},
          windowStates{windowStates} {
        const auto minimum = appearance.getDefaultApplicationMinimumSize();
        setMinimumSize(std::min(minimum.width, workspace.width), getMinimumHeight());
    }

    void DefaultApplicationWindow::onAttach() {
        SettingsWindow::onAttach();
        const auto addLabel = [this](const std::string &label) {
            createFormRow(appearance.getSettingsFieldHeight())->create<ui::Text>(ui::Alignment::LEFTCENTER, label);
        };
        addLabel(filename);
        const auto type = associations.typeLabel.empty() ? _T("etabli_default_application_unknown_type")
                                                         : associations.typeLabel;
        addLabel(std::vformat(_T("etabli_default_application_type"), std::make_format_args(type)));

        if (associations.openSystemSettings) {
            const auto row = createFormRow(appearance.getSettingsFieldHeight(), ui::Alignment::BOTTOM);
            const auto button = row->create<ui::Button>(ui::Alignment::FILL);
            button->create<ui::Text>(ui::Alignment::CENTER, _T("etabli_default_application_system_settings"));
            subscribe(ui::UIEvent::OnClick, button->id, [this](const auto &) {
                runAction(associations.openSystemSettings);
            });
        } else if (associations.setCustomCommand) {
            createCustomCommandSection();
        }

        tree = getForm().create<ui::TreeView>(ui::Alignment::FILL, getScrollBar());
        tree->updateItems([this] {
            const auto current = tree->addItem(std::make_shared<ui::Text>(_T("etabli_default_application_current")));
            currentApplication = std::make_shared<ui::Panel>();
            tree->addItem(current, currentApplication);
            populateApplicationRow(
                *currentApplication,
                associations.defaultLabel.empty() ? _T("etabli_default_application_none") : associations.defaultLabel,
                associations.defaultIcon);
            if (associations.openSystemSettings) {
                return;
            }

            std::ranges::stable_sort(associations.choices, {}, &DefaultApplicationChoice::label);
            for (const bool recommended : {true, false}) {
                const auto group = tree->addItem(
                    std::make_shared<ui::Text>(_T(
                        recommended ? "etabli_default_application_recommended" : "etabli_default_application_other")));
                for (std::size_t index = 0; index < associations.choices.size(); ++index) {
                    const auto &choice = associations.choices[index];
                    if (choice.recommended != recommended) {
                        continue;
                    }
                    const auto row = std::make_shared<ui::Panel>();
                    const auto item = tree->addItem(group, row);
                    item->setUserData(index);
                    populateApplicationRow(*row, choice.label, choice.icon);
                }
                if (group->children.empty()) {
                    tree->addItem(group, std::make_shared<ui::Text>(_T("etabli_default_application_no_choices")));
                }
            }
        });
        tree->expandAll();
        subscribe(ui::UIEvent::OnClickItem, tree->id, [this](const EventMessage<ui::UIEventClickItem> &event) {
            activateItem(std::dynamic_pointer_cast<ui::TreeView::Item>(event.payload.item));
        });
        subscribe(OnGeometryCommitted, id, [this](const auto &) { saveState(); });
        subscribe(ui::UIEvent::OnClose, id, [this](const auto &) {
            saveState();
            close();
        });
    }

    void DefaultApplicationWindow::createCustomCommandSection() {
        getForm().skipInvisibleChildren(true);
        const auto height = appearance.getSettingsFieldHeight();
        const auto commandRow = createFormRow(height, ui::Alignment::BOTTOM);
        customCommand = commandRow->create<ui::TextEdit>(ui::Alignment::FILL);
        const auto hintRow = createFormRow(height, ui::Alignment::BOTTOM);
        hintRow->create<ui::Text>(ui::Alignment::LEFTCENTER, _T("etabli_custom_command_hint"));
        commandRow->setVisible(false);
        hintRow->setVisible(false);

        const auto toggle = createFormRow(height, ui::Alignment::BOTTOM)->create<ui::Button>(ui::Alignment::FILL);
        const auto arrow = toggle->create<ui::Arrow>(ui::Alignment::LEFTCENTER, ui::Arrow::RIGHT);
        const auto side = appearance.getDefaultApplicationIconSize();
        arrow->setSize(side, side);
        toggle->create<ui::Text>(ui::Alignment::LEFTCENTER, _T("etabli_custom_command"));
        subscribe(ui::UIEvent::OnClick, toggle->id, [this, commandRow, hintRow, arrow](const auto &) {
            const auto expanded = !commandRow->isVisible();
            commandRow->setVisible(expanded);
            hintRow->setVisible(expanded);
            arrow->setOrientation(expanded ? ui::Arrow::DOWN : ui::Arrow::RIGHT);
            getForm().resizeChildren();
            if (expanded) {
                customCommand->setFocus();
            }
        });
    }

    bool DefaultApplicationWindow::onKeyDown(KeyCode key) {
        if (key == KeyCode::escape) {
            requestClose();
            return true;
        }
        if (key == KeyCode::enter || key == KeyCode::keypadEnter) {
            if (customCommand && getFocusedWidget() == customCommand) {
                const auto command = customCommand->getText();
                if (command.find_first_not_of(" \t\r\n") != std::string::npos) {
                    runAction([this, &command] { showDefaultApplication(associations.setCustomCommand(command), {}); });
                }
                return true;
            }
            if (tree && getFocusedWidget() == tree && activateItem(tree->getSelectedItem())) {
                return true;
            }
        }
        return SettingsWindow::onKeyDown(key);
    }

    void DefaultApplicationWindow::showDefaultApplication(
        std::string label,
        FileApplicationIcon icon) {
        associations.defaultLabel = std::move(label);
        associations.defaultIcon = std::move(icon);
        populateApplicationRow(*currentApplication, associations.defaultLabel, associations.defaultIcon);
    }

    void DefaultApplicationWindow::populateApplicationRow(
        ui::Panel &row,
        const std::string &label,
        const FileApplicationIcon &icon) {
        row.removeAll();
        row.setDrawBackground(false);
        const auto side = appearance.getDefaultApplicationIconSize();
        const auto cell = row.create<ui::Panel>(ui::Alignment::LEFT);
        const auto cellWidth = side + appearance.getDefaultApplicationIconSpacing();
        cell->setSize(cellWidth, appearance.getSettingsFieldHeight());
        cell->setDrawBackground(false);
        std::shared_ptr<ui::Widget> image;
        try {
            if (!icon.png.empty()) {
                const auto texture = ctx().images.create(icon.png, label, vireo::ImageFormat::R8G8B8A8_SRGB);
                const auto raster = cell->create<ui::IconImage>(ui::Alignment::LEFTCENTER, *texture);
                raster->setUserData(texture);
                image = raster;
            } else if (icon.path.ends_with(".svg")) {
                image = cell->create<ui::IconSVG>(ui::Alignment::LEFTCENTER, icon.path, 0.0f);
            } else if (!icon.path.empty()) {
                image = cell->create<ui::IconImage>(ui::Alignment::LEFTCENTER, icon.path);
            }
        } catch (const std::exception &error) {
            Log::warning(label, " ", error.what());
        }
        if (!image) {
            const auto fallback = appearance.iconPath("etabli-applications.svg");
            image = cell->create<ui::IconSVG>(ui::Alignment::LEFTCENTER, fallback.string(), 0.0f);
        }
        image->setSize(side, side);
        const auto text = row.create<ui::Text>(ui::Alignment::LEFTCENTER, label);
        float textWidth{};
        float textHeight{};
        text->getSize(textWidth, textHeight);
        const auto rowHeight = std::max(appearance.getSettingsFieldHeight(), textHeight);
        row.setSize(cellWidth + textWidth + appearance.getDefaultApplicationIconSpacing(), rowHeight);
        auto &item = *row.getParent();
        item.setSize(item.getRequestedWidth(), rowHeight);
        item.resizeChildren();
    }

    bool DefaultApplicationWindow::activateItem(const std::shared_ptr<ui::TreeView::Item> &item) {
        if (!item) {
            return false;
        }
        if (!item->children.empty()) {
            tree->expand(item, !item->expanded);
            return true;
        }
        const auto *index = std::any_cast<std::size_t>(&item->getUserData());
        if (!index) {
            return false;
        }
        const auto &choice = associations.choices.at(*index);
        runAction([this, &choice] {
            choice.select();
            showDefaultApplication(choice.label, choice.icon);
        });
        return true;
    }

    void DefaultApplicationWindow::runAction(const std::function<void()> &action) {
        try {
            action();
        } catch (const std::exception &error) {
            const auto title = _T("etabli_default_application_failed");
            Log::warning(title, " ", error.what());
            const auto dialog = std::make_shared<ui::ConfirmDialog>(
                title,
                error.what(),
                std::vector<std::string>{_T("etabli_logout_close")});
            dialog->setOnClose([weak = std::weak_ptr{dialog}](auto) {
                if (const auto confirmation = weak.lock()) {
                    confirmation->close();
                }
            });
            dialog->add(static_cast<const ui::Window &>(*this));
            dialog->show();
        }
    }

    void DefaultApplicationWindow::saveState() const {
        if (!usesNativeFrame()) {
            windowStates.save(STATE_KEY, {.rect = getRect()});
        }
    }
}
