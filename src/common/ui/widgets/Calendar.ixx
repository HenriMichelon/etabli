export module etabli.ui.calendar;

import std;
import etabli.event_manager;
import etabli.ui.panel;
import etabli.ui.text;

export namespace etabli::ui {
    struct CalendarStyle {
        float width;
        float height;
        float cellPadding;
        std::string panelResource;
        std::string todayResource;
        std::string iconResource;
        std::string previousIcon;
        std::string nextIcon;
        float iconScale;
        float iconStrokeWidth;
    };

    struct CalendarLocale {
        std::array<std::string, 12> months;
        std::array<std::string, 7> weekdays;
        std::chrono::weekday firstDay;
        unsigned minimumDaysInFirstWeek;
    };

    class Calendar final : public Panel {
    public:
        inline static constexpr Event<> ON_MONTH_CHANGED{};

        Calendar(
            CalendarStyle style,
            CalendarLocale locale,
            std::chrono::year_month_day today,
            std::optional<std::chrono::year_month> initialMonth = std::nullopt);

        std::chrono::year_month getMonth() const { return month; }

    private:
        CalendarStyle style;
        CalendarLocale locale;
        std::chrono::year_month_day today;
        std::chrono::year_month month;
        std::shared_ptr<Text> monthLabel;
        std::shared_ptr<Text> yearLabel;
        std::array<std::shared_ptr<Text>, 6> weekLabels;
        std::array<std::shared_ptr<Text>, 42> dayLabels;
        std::array<std::shared_ptr<Panel>, 42> dayHighlights;

        void onAttach() override;
        void changeMonth(std::chrono::months offset);
        void updateLabels();
        std::chrono::sys_days firstWeek(std::chrono::year year) const;
    };
}
