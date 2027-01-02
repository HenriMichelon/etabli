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

module etabli.ui.dialog_box;

import std;
import etabli.utils;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.line;
import etabli.ui.cross_mark;

namespace etabli::ui {

    DialogBox::DialogBox(
        const std::string &title,
        const std::vector<std::string> &buttons,
        const float width,
        const float height)
        : Widget{DIALOG},
          buttonContents{DialogButton::fromLabels(buttons)},
          title{title},
          width{width},
          height{height},
          buttonWidth{DEFAULT_BUTTON_WIDTH + 2 * DEFAULT_BUTTON_PADDING},
          buttonHeight{DEFAULT_BUTTON_HEIGHT + 2 * DEFAULT_BUTTON_PADDING} {
        consumeMouseEvent = true;
        drawBackground = false;
    }

    void DialogBox::setResources(
        const std::string &resBox,
        const std::string &resSeparator,
        const std::string &resButton) {
        if (box != nullptr) {
            return;
        }
        DialogButton::validate(buttonContents);
        setSize(0.0f, 0.0f);
        box = add(
            std::make_shared<Box>(),
            Alignment::CENTER,
            resBox + ";width=" + std::to_string(width) + ";height=" + std::to_string(height),
            true);
        box->setPadding(DEFAULT_TITLE_PADDING);
        auto titlePadding = DEFAULT_TITLE_PADDING;
        auto titleHeight = 0.0f;
        for (const auto &[option, target] :
             {std::pair{"dialog_title_padding", &titlePadding}, std::pair{"dialog_title_height", &titleHeight}}) {
            const auto value = getStyle().getOption(option);
            auto parsed = 0.0f;
            const auto result = std::from_chars(value.data(), value.data() + value.size(), parsed);
            if (result.ec == std::errc{} && result.ptr == value.data() + value.size() && std::isfinite(parsed) &&
                parsed >= 0.0f) {
                *target = parsed;
            }
        }
        const auto titleBackground = getStyle().getOption("color_dialog_title_background");
        const auto titleBar = box->create<Box>(
            titleBackground.empty() ? "style=FLAT;color=0,0,0,0" : "style=FLAT;color=" + titleBackground,
            Alignment::TOP);
        titleBar->setPadding(titlePadding);
        titleBar->skipInvisibleChildren(true);
        closeButton = titleBar->create<Button>(resButton, Alignment::RIGHTCENTER);
        closeButton->setVisible(closeButtonVisible);
        titleText = titleBar->create<Text>(titleBackground.empty() ? Alignment::CENTER : Alignment::LEFTCENTER, title);
        titleText->setColorRole("dialog_title_text");
        const auto size = titleText->getRequestedHeight();
        closeButton->setSize(size / getWindow().getAspectRatio(), size);
        closeButton->create<CrossMark>("height=" + std::to_string(size * 0.6f), Alignment::CENTER);
        titleBar->setSize(0.0f, std::max(titleHeight, size + 2 * titlePadding));
        titleSeparator = box->create<HLine>(resSeparator, Alignment::TOP);
        buttonBar = box->create<Widget>(Alignment::BOTTOM);
        buttonBar->setSize(0, buttonHeight + 2 * DEFAULT_PADDING);
        buttonBar->setPadding(DEFAULT_PADDING);
        auto iconSize = 16.0f;
        auto iconSpacing = DEFAULT_BUTTON_PADDING;
        for (const auto &[option, target] :
             {std::pair{"dialog_button_icon_size", &iconSize}, std::pair{"dialog_button_icon_spacing", &iconSpacing}}) {
            const auto value = getStyle().getOption(option);
            auto parsed = 0.0f;
            const auto result = std::from_chars(value.data(), value.data() + value.size(), parsed);
            if (result.ec == std::errc{} && result.ptr == value.data() + value.size() && std::isfinite(parsed) &&
                parsed >= 0.0f) {
                *target = parsed;
            }
        }
        buttons.resize(buttonContents.size());
        const auto resSize = ";width=" + std::to_string(buttonWidth) + ";height=" + std::to_string(buttonHeight);
        auto maxButtonHeight = buttonHeight;
        for (auto index = static_cast<int32>(buttonContents.size()) - 1; index >= 0; --index) {
            auto &item = buttons[index];
            const auto &description = buttonContents[index];
            item.button = buttonBar->create<Button>(resButton + resSize, Alignment::RIGHTCENTER);
            item.button->setPadding(DEFAULT_BUTTON_PADDING);
            const auto group = item.button->create<Widget>(Alignment::CENTER);
            auto contentWidth = 0.0f;
            auto contentHeight = 0.0f;
            if (!description.getText().empty()) {
                item.text = group->add(
                    std::make_shared<Text>(description.getText()),
                    description.getIconPosition() == DialogButton::IconPosition::LEFT ? Alignment::RIGHTCENTER
                                                                                      : Alignment::LEFTCENTER,
                    "",
                    true);
                contentWidth = item.text->getRequestedWidth();
                contentHeight = item.text->getRequestedHeight();
            }
            if (const auto &icon = description.getIcon(); icon != nullptr) {
                const auto iconWidth = icon->getRequestedWidth() > 0.0f ? icon->getRequestedWidth()
                                                                        : iconSize / getWindow().getAspectRatio();
                const auto iconHeight = icon->getRequestedHeight() > 0.0f ? icon->getRequestedHeight() : iconSize;
                icon->setSize(iconWidth, iconHeight);
                group->add(
                    icon,
                    description.getIconPosition() == DialogButton::IconPosition::LEFT ? Alignment::LEFTCENTER
                                                                                      : Alignment::RIGHTCENTER,
                    "",
                    true);
                contentWidth += iconWidth + (item.text != nullptr ? iconSpacing / getWindow().getAspectRatio() : 0.0f);
                contentHeight = std::max(contentHeight, iconHeight);
            }
            group->setSize(contentWidth, contentHeight);
            const auto itemHeight = std::max(
                buttonHeight,
                contentHeight + 2 * (item.button->getPadding() + item.button->getVBorder()));
            item.button->setSize(
                std::max(buttonWidth, contentWidth + 2 * (item.button->getPadding() + item.button->getHBorder())),
                itemHeight);
            maxButtonHeight = std::max(maxButtonHeight, itemHeight);
        }
        buttonBar->setSize(0.0f, maxButtonHeight + 2 * DEFAULT_PADDING);
        content = box->create<Widget>(Alignment::FILL);
        content->setPadding(DEFAULT_PADDING);
    }

    void DialogBox::eventAttach() {
        Widget::eventAttach();
        subscribe(UIEvent::OnClick, closeButton->id, [this](const EventMessage<UIEventClick> &) {
            if (closeAction) {
                closeAction();
            } else {
                ctx().events.push(UIEvent::OnClose, id);
            }
        });
        for (auto index = 0; index < getCount(); ++index) {
            const auto &item = buttons[index];
            subscribe(UIEvent::OnClick, item.button->id, [this, index](const EventMessage<UIEventClick> &) {
                select(index);
            });
        }
        subscribe(UIEvent::OnKeyDown, getWindow().id, [this](const EventMessage<UIEventKeyb> &event) {
            switch (event.payload.key) {
            case KeyCode::enter:
                select(defaultButton);
                break;
            case KeyCode::escape:
                select(cancelButton);
                break;
            default:
                break;
            }
        });
    }

    void DialogBox::setCloseButtonVisible(const bool visible) {
        closeButtonVisible = visible;
        if (closeButton) {
            closeButton->setVisible(visible);
        }
    }

    void DialogBox::setCloseAction(std::function<void()> action) { closeAction = std::move(action); }

    void DialogBox::setTitleSeparatorVisible(bool visible) {
        require([&] { return titleSeparator != nullptr; }, "DialogBox must be attached before changing the separator");
        box->skipInvisibleChildren(true);
        titleSeparator->setVisible(visible);
    }

    void DialogBox::setButtonBarVisible(bool visible) {
        auto &bar = getButtonBar();
        box->skipInvisibleChildren(true);
        bar.setVisible(visible);
    }

    void DialogBox::setTitle(const std::string &title) {
        this->title = title;
        if (titleText != nullptr) {
            titleText->setText(title);
        }
    }

    Widget &DialogBox::getContent() const {
        require([&] { return content != nullptr; }, "DialogBox must be added to a Window before being filled");
        return *content;
    }

    Widget &DialogBox::getButtonBar() const {
        require([&] { return buttonBar != nullptr; }, "DialogBox must be attached before accessing the button bar");
        return *buttonBar;
    }

    std::shared_ptr<Button> DialogBox::getButton(const int32 index) const {
        if ((index < 0) || (index >= getCount())) {
            return nullptr;
        }
        return buttons[index].button;
    }

    void DialogBox::setButtons(const std::vector<DialogButton> &contents) {
        if (isAttached()) {
            throw std::runtime_error("Dialog buttons must be configured before attachment.");
        }
        DialogButton::validate(contents);
        buttonContents = contents;
    }

    void DialogBox::select(const int32 index) const {
        if ((index < 0) || (index >= getCount())) {
            return;
        }
        const auto &item = buttons[index];
        if (!item.button->isEnabled()) {
            return;
        }
        ctx().events.push(UIEvent::OnSelectItem, {.index = index, .item = item.button}, id);
    }

}
