export module etabli.app.date_time_bar_item;

import std;
import etabli.resources.font;
import etabli.ui.panel;
import etabli.ui.text;

export namespace etabli {
    class DateTimeBarItem : public ui::Panel {
    public:
        DateTimeBarItem(
            std::string dateFormat,
            std::string timeFormat);

    protected:
        void onAttach() override;
        void eventAspectRatioChanged() override;

    private:
        std::string dateFormat;
        std::string timeFormat;
        std::shared_ptr<ui::Text> clock;
        std::optional<std::tuple<std::shared_ptr<Font>, float, float, TextDirection, std::string, std::size_t>>
            clockMetrics;
        std::optional<std::chrono::sys_seconds> displayedSecond;

        void updateClock();
        void updateClockWidth(
            std::string_view effectiveDateFormat,
            std::string_view effectiveTimeFormat,
            std::size_t yearWidth);
    };
}
