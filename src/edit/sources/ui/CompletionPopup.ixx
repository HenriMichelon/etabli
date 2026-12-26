export module etabli.edit.sources.completion_popup;

import std;
import etabli.ui;
import etabli.edit.sources.lsp_types;

export namespace etabli::edit {

    class CompletionPopup : public etabli::ui::Popup {
    public:
        using Popup::Popup;

        void showItems(float width,
                       float lineHeight,
                       float fontScale,
                       const std::vector<CompletionItem> &items);

        void moveSelection(int delta) const;

        std::optional<CompletionItem> takeSelectedItem();

    private:
        float lineHeight{0.0f};
        std::vector<CompletionItem> items;
        std::shared_ptr<etabli::ui::ListBox> list;
    };

}
