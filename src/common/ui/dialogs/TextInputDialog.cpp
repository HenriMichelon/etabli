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

module etabli.ui.text_input_dialog;

import etabli.context;
import etabli.ui.alignment;
import etabli.ui.event;

namespace etabli::ui {

    TextInputDialog::TextInputDialog(
        const std::string &title,
        const std::vector<std::string> &buttons,
        const Callback &onValidate,
        const float width,
        const float height,
        const std::string &dialogResource,
        const std::string &textEditResource)
        : ModalDialog(
              title,
              buttons,
              width,
              height,
              dialogResource),
          onValidate(onValidate),
          editResource(textEditResource) {}

    void TextInputDialog::setText(const std::string &text) {
        this->text = text;
        if (edit) {
            edit->setText(text);
            edit->setCaretAtEnd();
        }
    }

    void TextInputDialog::onShow() {
        if (edit != nullptr) {
            edit->setFocus();
            edit->setCaretAtEnd();
        }
    }

    void TextInputDialog::_eventAttach() {
        ModalDialog::_eventAttach();
        auto &dialog = getDialog();
        dialog.setDefaultButton(BUTTON_ACTION);
        dialog.setCancelButton(BUTTON_CANCEL);
        auto &content = dialog.getContent();
        edit = content.create<etabli::ui::TextEdit>(editResource, Alignment::TOP, text);
        if (edit->getHeight() <= 0.0f) {
            float width, height;
            getFont()->getSize("X", getFontScale(), width, height);
            edit->setSize(0.0f, height + DEFAULT_EDIT_PADDING * 2.0f);
        }
        edit->setCaretAtEnd();
        message = content.create<etabli::ui::Text>(etabli::ui::Alignment::TOP);
        edit->setFocus();
        subscribe(etabli::ui::UIEvent::OnSelectItem, dialog.id, [this](const EventMessage<UIEventItem> &event) {
            const auto button = event.payload.index;
            ctx().defer.push([this, button] {
                if (button == BUTTON_ACTION) {
                    const auto &newText = edit->getText();
                    if (newText == this->text) {
                        hide();
                        return;
                    }
                    const auto &validateMessage = onValidate(newText);
                    if (!validateMessage.empty()) {
                        message->setText(validateMessage);
                        return;
                    }
                }
                hide();
            });
        });
    }
}
