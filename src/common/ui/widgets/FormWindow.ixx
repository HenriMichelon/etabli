export module etabli.ui.form_window;

import std;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.floating_window;
import etabli.ui.panel;
import etabli.ui.text;

export namespace etabli::ui {
    struct FormActionButton {
        std::shared_ptr<Button> button;
        std::shared_ptr<Text> label;
    };

    class FormWindow : public FloatingWindow {
    public:
        FormWindow(
            FloatingWindowConfiguration configuration,
            FloatingWindowStyle style,
            float margin);
        void onAttach() override;
        void onDetach() override;

    protected:
        Panel &getForm() const;
        std::shared_ptr<Panel> createFormRow(
            float height,
            Alignment alignment = Alignment::TOP);
        std::shared_ptr<Panel> createLabeledFormRow(
            float height,
            float labelWidth,
            const std::string &label);
        FormActionButton createFormButton(
            Panel &row,
            float width,
            const std::string &label,
            std::function<void()> action,
            Alignment alignment = Alignment::RIGHT);

    private:
        float margin;
        std::shared_ptr<Panel> form;
    };
}
