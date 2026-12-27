export module etabli.edit.projects.flutter.toolbar;

import std;
import etabli.edit.context;
import etabli.edit.projects.flutter.actions;
import etabli.edit.ui.theme;
import etabli.event_handler_manager;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.drop_down_list;

export namespace etabli::edit {
    class FlutterToolBar : public ui::Widget {
    public:
        FlutterToolBar(
            Context &context,
            const Theme &theme,
            EventId projectId);

        void onAttach() override;
        void onDetach() override;

    private:
        Context &context;
        const Theme &theme;
        EventId projectId;
        std::shared_ptr<ui::DropDownList> selector;
        std::shared_ptr<ui::Button> refreshButton;
        std::shared_ptr<ui::Button> runButton;
        std::shared_ptr<ui::Button> debugButton;
        std::shared_ptr<ui::Button> buildButton;
        std::shared_ptr<ui::Button> stopButton;
        std::shared_ptr<ui::Button> restartButton;
        std::shared_ptr<ui::Button> hotRestartButton;
        FlutterState state;

        void resizeControls();
        void update(FlutterState state);
        void send(FlutterOperation operation) const;
    };
}
