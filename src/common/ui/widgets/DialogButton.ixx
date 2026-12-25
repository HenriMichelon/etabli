export module etabli.ui.dialog_button;

import std;
import etabli.ui.core;

export namespace etabli::ui {

    /** Content of a dialog button */
    class DialogButton {
    public:
        enum class IconPosition { LEFT, RIGHT };

        DialogButton(
            const std::string &text = "",
            const std::shared_ptr<Widget> &icon = nullptr,
            IconPosition position = IconPosition::LEFT);

        const auto &getText() const { return text; }

        const auto &getIcon() const { return icon; }

        auto getIconPosition() const { return position; }

        static std::vector<DialogButton> fromLabels(const std::vector<std::string> &labels);
        static void validate(const std::vector<DialogButton> &buttons);

    private:
        std::string text;
        std::shared_ptr<Widget> icon;
        IconPosition position;
    };

}
