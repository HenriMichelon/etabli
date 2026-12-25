module etabli.ui.dialog_button;

import std;

namespace etabli::ui {

    DialogButton::DialogButton(
        const std::string &text,
        const std::shared_ptr<Widget> &icon,
        const IconPosition position)
        : text{text},
          icon{icon},
          position{position} {
        if (text.empty() && icon == nullptr) {
            throw std::runtime_error("A dialog button requires text or an icon.");
        }
    }

    std::vector<DialogButton> DialogButton::fromLabels(const std::vector<std::string> &labels) {
        auto contents = std::vector<DialogButton>{};
        contents.reserve(labels.size());
        for (const auto &label : labels) {
            contents.emplace_back(label);
        }
        return contents;
    }

    void DialogButton::validate(const std::vector<DialogButton> &buttons) {
        auto icons = std::set<const Widget *>{};
        for (const auto &button : buttons) {
            if (button.icon &&
                (button.icon->getParent() || button.icon->isAttached() || !icons.insert(button.icon.get()).second)) {
                throw std::runtime_error("Each dialog button icon must be unattached and used by only one button.");
            }
        }
    }

}
