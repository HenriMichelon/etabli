export module etabli.ui.text_input_dialog;

import etabli.types;
import etabli.ui.dialog_box;
import etabli.ui.modal_dialog;
import etabli.ui.text;
import etabli.ui.text_edit;

export namespace etabli::ui {

    class TextInputDialog : public ModalDialog {
    public:
        using Callback = std::function<std::string(const std::string &text)>;

        static constexpr etabli::int32 BUTTON_ACTION{0};
        static constexpr etabli::int32 BUTTON_CANCEL{1};

        //! Default space kept above and below the line of text of the field
        static constexpr float DEFAULT_EDIT_PADDING{6.0f};

        TextInputDialog(
            const std::string &title,
            const std::vector<std::string> &buttons,
            const Callback &onValidate,
            float width = DialogBox::DEFAULT_WIDTH,
            float height = DialogBox::DEFAULT_HEIGHT,
            const std::string &dialogResource = "",
            const std::string &textEditResource = "");

        void setText(const std::string &text);

        void onShow() override;

        auto getTextEdit() { return edit; }

        auto getMessage() { return message; }

        void _eventAttach() override;

    private:
        const std::string editResource;
        std::string text;
        std::shared_ptr<Text> message;
        std::shared_ptr<TextEdit> edit;
        Callback onValidate;
    };

}
