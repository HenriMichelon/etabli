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

module etabli.ui.modal_dialog;

import std;
import etabli.native_window;
import etabli.utils;
import etabli.renderers.vector_2d;
import etabli.ui.core;
import etabli.ui.event;

namespace etabli::ui {

    ModalDialog::ModalDialog(
        const std::string &title,
        const std::vector<std::string> &buttons,
        const float width,
        const float height,
        const std::string &resource)
        : Window{centered(
              width,
              height)},
          buttonContents{DialogButton::fromLabels(buttons)},
          title{title},
          resource{resource} {
        setModal(true);
    }

    Rect ModalDialog::centered(
        const float width,
        const float height) {
        return {(VECTOR_2D_SCREEN_SIZE - width) / 2.0f, (VECTOR_2D_SCREEN_SIZE - height) / 2.0f, width, height};
    }

    void ModalDialog::add(const Widget &parent) { add(parent.getWindow()); }

    void ModalDialog::add(const Window &parent) {
        require(
            [&] { return parent.isAttached(); },
            "the Window opening a ModalDialog must be added to a native window");
        inheritStyle(parent);
        const auto canvasHeight = parent.getRenderer().getCanvasHeight();
        setPos(
            std::max(0.0f, (VECTOR_2D_SCREEN_SIZE - getWidth()) / 2.0f),
            std::max(0.0f, (canvasHeight - getHeight()) / 2.0f));
        parent.getNativeWindow().addUiWindow(shared_from_this());
        setVisible(false);
    }

    void ModalDialog::_eventAttach() {
        Window::_eventAttach();
        if (!closeButtonVisibilityOverridden) {
            closeButtonVisible = getStyle().getOption("dialog_close_button_visible") == "true";
        }
        dialog = std::make_shared<DialogBox>(title, std::vector<std::string>{}, getWidth(), getHeight());
        dialog->setButtons(buttonContents);
        dialog->setButtonSize(buttonWidth, buttonHeight);
        dialog->setCloseButtonVisible(closeButtonVisible);
        subscribe(UIEvent::OnClose, dialog->id, [this](const EventMessage<void> &) {
            const auto cancelButton = dialog->getCancelButton();
            if (cancelButton >= 0 && cancelButton < dialog->getCount()) {
                dialog->select(cancelButton);
            } else {
                close();
            }
        });
        setWidget(dialog, resource, 0);
    }

    void ModalDialog::setButtons(const std::vector<DialogButton> &buttons) {
        if (isAttached()) {
            throw std::runtime_error("Dialog buttons must be configured before attachment.");
        }
        DialogButton::validate(buttons);
        buttonContents = buttons;
    }

    void ModalDialog::setCloseButtonVisible(const bool visible) {
        closeButtonVisibilityOverridden = true;
        closeButtonVisible = visible;
        if (dialog && isAttached()) {
            dialog->setCloseButtonVisible(visible);
        }
    }

    DialogBox &ModalDialog::getDialog() const {
        require([&] { return dialog != nullptr; }, "ModalDialog must be opened before being filled");
        return *dialog;
    }

}
