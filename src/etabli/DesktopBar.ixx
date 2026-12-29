export module etabli.app.desktop_bar;

import std;
import etabli.app.theme;
import etabli.resources.font;
import etabli.running_applications;
import etabli.ui.box;
import etabli.ui.button;
import etabli.ui.menu;
import etabli.ui.panel;
import etabli.ui.text;

export namespace etabli {

    class DesktopBar : public ui::Box {
    public:
        DesktopBar(
            const theme::Theme &appearance,
            std::string dateFormat,
            std::string timeFormat);

    protected:
        void onAttach() override;
        void eventAspectRatioChanged() override;

    private:
        const theme::Theme &appearance;
        std::string dateFormat;
        std::string timeFormat;
        std::shared_ptr<ui::Panel> clockPanel;
        std::shared_ptr<ui::Text> clock;
        std::optional<std::tuple<std::shared_ptr<Font>, float, float, TextDirection, std::string, std::size_t>>
            clockMetrics;
        std::shared_ptr<ui::Button> applicationsButton;
        std::shared_ptr<ui::Text> applicationsLabel;
        std::weak_ptr<ui::PopupMenu> applicationsPopup;
        std::optional<std::vector<RunningApplication>> applications;
        std::optional<std::chrono::sys_seconds> displayedSecond;

        void updateClock();
        void updateClockWidth(
            std::string_view effectiveDateFormat,
            std::string_view effectiveTimeFormat,
            std::size_t yearWidth);
        void updateApplications();
        void populateApplications(ui::MenuBox &menu) const;
        void openApplications();
    };
}
