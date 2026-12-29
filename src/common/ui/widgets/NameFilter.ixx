export module etabli.ui.name_filter;

import std;
import etabli.ui.core;
import etabli.ui.text_edit;

export namespace etabli::ui {
    class NameFilter {
    public:
        void attach(
            Window &window,
            Widget &content,
            float height,
            std::function<void()> changed);
        void detach();
        bool input(
            Window &window,
            const std::string &text);
        bool clear();
        bool hasFocus() const;
        bool matches(std::string_view name) const;

    private:
        std::shared_ptr<TextEdit> field;
        std::weak_ptr<Widget> previousFocus;
        std::string text;
        std::string foldedText;
        std::function<void()> changed;

        void setText(const std::string &value);
        void apply(const std::string &value);
    };
}
