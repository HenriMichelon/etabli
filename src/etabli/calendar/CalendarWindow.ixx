export module etabli.app.calendar_window;

import std;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.geometry_2d;
import etabli.ui.calendar;
import etabli.ui.floating_window;

export namespace etabli {
    ui::CalendarLocale getCalendarLocale();
    std::chrono::year_month_day getCalendarToday();

    class CalendarWindow final : public ui::FloatingWindow {
    public:
        inline static const WindowStateKey STATE_KEY{"calendar", ""};

        CalendarWindow(
            Rect workspace,
            Rect rect,
            const theme::Theme &appearance,
            std::string_view savedMonth);

        WindowState getState() const;
        const std::shared_ptr<ui::Calendar> &getCalendar() const { return calendar; }

    private:
        ui::CalendarStyle style;
        std::optional<std::chrono::year_month> initialMonth;
        std::shared_ptr<ui::Calendar> calendar;

        void onAttach() override;
    };
}
