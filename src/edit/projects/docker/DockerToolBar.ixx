export module etabli.edit.projects.docker.toolbar;

import std;
import etabli.edit.context;
import etabli.edit.ui.theme;
import etabli.event_handler_manager;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.drop_down_list;

export namespace etabli::edit {
    class DockerToolBar : public ui::Widget {
    public:
        DockerToolBar(
            Context &context,
            const Theme &theme,
            EventId projectId);

        void onAttach() override;
        void onDetach() override;

    private:
        Context &context;
        const Theme &theme;
        EventId projectId;
        std::shared_ptr<ui::DropDownList> services;
        std::array<std::shared_ptr<ui::Button>, 3> buttons;
        std::vector<std::string> serviceNames;

        void resizeControls();
    };
}
