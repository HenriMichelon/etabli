export module etabli.edit.ui.settings.launch_profiles;

import std;
import etabli.ui.tooltip;
import etabli.edit.launch_profile;
import etabli.edit.launch_profiles;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.drop_down_list;
import etabli.ui.text;
import etabli.ui.text_edit;

export namespace etabli::edit {
    class LaunchProfilesPage : public ui::Widget {
    public:
        LaunchProfilesPage(
            std::shared_ptr<LaunchProfiles> profiles,
            std::function<LaunchProfileOptions()> options,
            ui::TooltipManager &tooltips);

        void onAttach() override;

    private:
        std::shared_ptr<LaunchProfiles> profiles;
        std::function<LaunchProfileOptions()> options;
        ui::TooltipManager &tooltips;
        std::shared_ptr<ui::DropDownList> selector;
        std::shared_ptr<ui::Button> remove;
        std::shared_ptr<ui::TextEdit> name;
        std::shared_ptr<ui::TextEdit> directory;
        std::shared_ptr<ui::TextEdit> arguments;
        std::shared_ptr<ui::TextEdit> environment;
        std::shared_ptr<ui::TextEdit> entryPoint;
        std::shared_ptr<ui::DropDownList> targets;
        std::shared_ptr<ui::DropDownList> devices;
        std::shared_ptr<ui::DropDownList> behavior;
        std::shared_ptr<ui::Text> status;
        std::vector<std::string> deviceIds;

        void load();
        void updateChoices(
            const LaunchProfileOptions &available,
            const LaunchProfile &profile);
        void save();
    };
}
