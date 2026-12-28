export module etabli.edit.sources.markdown_preview;

import std;
import etabli.ui.core;
import etabli.ui.rich_text_area;

export namespace etabli::edit {
    class MarkdownPreview : public ui::Widget {
    public:
        MarkdownPreview(std::filesystem::path path);

        void onAttach() override;
        void onDetach() override;
        void onShow() override;
        void setMarkdown(std::string text);

    private:
        std::filesystem::path path;
        std::string markdown;
        std::shared_ptr<ui::RichTextArea> document;
        bool dirty{true};

        void refreshDocument();
        void openLink(std::string_view target) const;
    };
}
