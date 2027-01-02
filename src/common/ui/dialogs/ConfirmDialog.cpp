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

module etabli.ui.confirm_dialog;

import etabli.context;
import etabli.ui.alignment;
import etabli.ui.event;

namespace etabli::ui {

    ConfirmDialog::ConfirmDialog(
        const std::string &title,
        const std::string &message,
        const std::vector<std::string> &buttons,
        const Callback &onClose,
        const float width,
        const float height,
        const std::string &resource)
        : ModalDialog{
              title,
              buttons,
              width,
              height,
              resource},
          message{message},
          onClose{onClose} {}

    void ConfirmDialog::_eventAttach() {
        ModalDialog::_eventAttach();
        auto &dialog = getDialog();
        dialog.setDefaultButton(BUTTON_CONFIRM);
        dialog.setCancelButton(dialog.getCount() - 1);
        buildMessage();
        subscribe(UIEvent::OnSelectItem, dialog.id, [this](const EventMessage<UIEventItem> &event) {
            const auto button = event.payload.index;
            ctx().defer.push([this, button] {
                selectedButton = button;
                hide();
                if (onClose) {
                    onClose(button);
                }
            });
        });
    }

    void ConfirmDialog::setMessage(const std::string &message) {
        if (this->message == message) {
            return;
        }
        this->message = message;
        buildMessage();
    }

    void ConfirmDialog::buildMessage() {
        if (!isAttached()) {
            return;
        }
        auto &content = getDialog().getContent();
        for (const auto &line : lines) {
            content.remove(line);
        }
        lines.clear();
        auto text = std::string{};
        for (const auto c : message + '\n') {
            if (c != '\n') {
                if (c != '\r') {
                    text += c;
                }
                continue;
            }
            lines.push_back(content.create<Text>(Alignment::TOPCENTER, text));
            text.clear();
        }
        content.refresh();
    }

}
