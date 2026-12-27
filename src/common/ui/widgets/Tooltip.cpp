module etabli.ui.tooltip;

import etabli.geometry_2d;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.event;
import etabli.ui.text;

namespace etabli::ui {

    Tooltip::Tooltip(
        const std::string &text,
        const float x,
        const float y)
        : Popup{
              x,
              y},
          text{text} {
        drawBackground = false;
    }

    void Tooltip::setResources(
        const std::string &resBox,
        const std::string &resText) {
        removeAll();
        textResource = resText;
        box = add(std::make_shared<Box>(), Alignment::FILL, resBox, true);
        content = create<Widget>(Alignment::FILL);
        content->setDrawBackground(false);
        content->setHBorder(textPadding);
        content->setVBorder(textPadding);
        rebuild();
    }

    void Tooltip::setText(const std::string &text) {
        this->text = text;
        if (content != nullptr) {
            rebuild();
        }
    }

    void Tooltip::setTextPadding(const float padding) {
        textPadding = padding;
        if (content == nullptr) {
            return;
        }
        content->setHBorder(textPadding);
        content->setVBorder(textPadding);
        rebuild();
    }

    void Tooltip::onAttach() {
        if (content == nullptr) {
            setResources();
        }
        rebuild();
        Popup::onAttach();
    }

    void Tooltip::rebuild() {
        content->removeAll();
        auto width = 0.0f;
        auto height = 0.0f;
        for (std::size_t start = 0; start <= text.size();) {
            const auto end = text.find('\n', start);
            const auto &line = text.substr(start, end == std::string::npos ? std::string::npos : end - start);
            const auto &item = content->create<Text>(textResource, Alignment::TOP, line);
            width = std::max(width, item->getRequestedWidth());
            height += item->getRequestedHeight() + 1.0f;
            if (end == std::string::npos) {
                break;
            }
            start = end + 1;
        }
        hangFromAnchor(width + textPadding * 2.0f, std::max(0.0f, height - 1.0f) + textPadding * 2.0f);
        refresh();
    }

    TooltipManager::TooltipManager(NativeWindow &nativeWindow) {
        screen = nativeWindow.createUiWindow(RECT_FULLSCREEN);
    }

    std::shared_ptr<Tooltip> TooltipManager::add(
        const std::shared_ptr<Widget> &parent,
        const std::string &text,
        const bool below) {
        auto tooltip = screen->create<Tooltip>(Alignment::NONE, text);
        tooltip->setResources(defaultBoxRes, defaultTextRes);
        tooltip->setVisible(false);
        tooltip->setUserData(events.subscribe(
            etabli::ui::UIEvent::OnMouseMove,
            parent->getNativeWindow().id,
            [this, parent, tooltip, below](const EventMessage<UIEventMouseMove> &e) {
                if (parent->isAttached() && parent->isVisible()) {
                    const auto &mouse = e.payload;
                    const auto rect = parent->getScreenRect();
                    if (rect.contains(mouse.x, mouse.y)) {
                        if (current != tooltip) {
                            if (timerShow) {
                                timerShow->stop();
                            }
                            current = tooltip;
                            timerShow = ctx().timers.create(TIME_BEFORE_SHOW, [parent, tooltip, rect, below] {
                                if (!parent->isAttached() || !parent->isVisible()) {
                                    return;
                                }
                                tooltip->setVisible(true);
                                const auto &area = tooltip->getParent()->getRect();
                                const auto x = std::clamp(rect.x, area.x, area.x + area.width - tooltip->getWidth());
                                tooltip->setPos(x, below ? rect.y - tooltip->getHeight() : rect.y + rect.height);
                            });
                        }
                        return;
                    }
                }
                tooltip->setVisible(false);
                if (current == tooltip) {
                    if (timerShow) {
                        timerShow->stop();
                        timerShow.reset();
                    }
                    current.reset();
                }
            }));
        return tooltip;
    }

    std::shared_ptr<Tooltip> TooltipManager::add(
        const std::shared_ptr<Widget> &parent,
        TextProvider provider,
        const bool below) {
        auto tooltip = add(parent, provider(), below);
        tooltip->subscribe(UIEvent::OnShow, tooltip->id, [tooltip, provider](const EventMessage<void> &) {
            const auto rect = tooltip->getRect();
            tooltip->setText(provider());
            tooltip->setPos(rect.x, rect.y);
        });
        return tooltip;
    }

    void TooltipManager::remove(const std::shared_ptr<Tooltip> &tooltip) {
        events.unsubscribe(std::any_cast<etabli::unique_id>(tooltip->getUserData()));
        if (current == tooltip) {
            if (timerShow) {
                timerShow->stop();
                timerShow.reset();
            }
            current.reset();
        }
        screen->remove(tooltip);
    }

    void TooltipManager::setResources(
        const std::string &resBox,
        const std::string &resText) {
        defaultBoxRes = resBox;
        defaultTextRes = resText;
    }

}
