export module etabli.edit.projects.cmake.toolbar;

import std;
import etabli.edit.context;
import etabli.edit.projects.cmake.actions;
import etabli.edit.ui.theme;
import etabli.event_handler_manager;
import etabli.event_manager;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.drop_down_list;

export namespace etabli::edit {
    class CMakeToolBar : public ui::Widget {
    public:
        CMakeToolBar(
            Context &context,
            const Theme &theme,
            EventId projectId);

        void onAttach() override;
        void onDetach() override;

    private:
        Context &context;
        const Theme &theme;
        EventId projectId;
        std::shared_ptr<ui::DropDownList> targets;
        std::shared_ptr<ui::DropDownList> debuggers;
        std::shared_ptr<ui::DropDownList> buildTypes;
        std::shared_ptr<ui::Button> configure;
        std::shared_ptr<ui::Button> build;
        std::shared_ptr<ui::Button> clean;
        std::shared_ptr<ui::Button> run;
        std::shared_ptr<ui::Button> debug;
        std::shared_ptr<ui::Button> stop;

        void resizeControls();
        void refreshControls(const CMakeToolbarState &state);
    };
}
