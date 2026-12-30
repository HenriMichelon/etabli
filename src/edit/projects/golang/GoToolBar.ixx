export module etabli.edit.projects.golang.toolbar;

import std;
import etabli.edit.context;
import etabli.edit.projects.golang.actions;
import etabli.edit.ui.theme;
import etabli.event_handler_manager;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.drop_down_list;

export namespace etabli::edit {
    class GoToolBar : public ui::Widget {
    public:
        GoToolBar(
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
        std::shared_ptr<ui::Button> runButton;
        std::shared_ptr<ui::Button> debugButton;
        std::shared_ptr<ui::Button> stopButton;
        std::vector<GoCommandState> commands;
        bool canLaunch{};
        bool canRunFile{};
        std::string stopTarget;

        void resizeControls();
        void updateButtons() const;
        const GoCommandState *selectedCommand() const;
    };
}
