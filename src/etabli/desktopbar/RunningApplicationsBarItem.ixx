export module etabli.app.running_applications_bar_item;

import std;
import etabli.app.theme;
import etabli.running_applications;
import etabli.ui.button;
import etabli.ui.menu;
import etabli.ui.text;
import etabli.window_backend;
import etabli.window_event;

export namespace etabli {
    class RunningApplicationsBarItem : public ui::Button {
    public:
        RunningApplicationsBarItem(const theme::Theme &appearance);

    protected:
        void onAttach() override;
        void onDetach() override;

    private:
        const theme::Theme &appearance;
        std::shared_ptr<ui::Text> applicationsLabel;
        std::weak_ptr<ui::PopupMenu> applicationsPopup;
        std::optional<std::vector<RunningApplication>> applications;
        std::optional<std::chrono::sys_seconds> lastUpdate;
        std::optional<std::uint64_t> toplevelRevision;
        std::vector<SessionToplevel> toplevels;

        void updateApplications();
        std::vector<std::string> getLabels() const;
        WindowSize getPopupSize() const;
        void populateApplications(ui::MenuBox &menu) const;
        void openApplications();
    };
}
