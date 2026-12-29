module etabli.app.desktop_bar;

import std;
import etabli.app.desktop_date_format;
import etabli.app.events;
import etabli.app.theme;
import etabli.event_manager;
import etabli.locale;
import etabli.main_loop;
import etabli.signal_manager;
import etabli.ui.alignment;
import etabli.ui.text;

namespace etabli {
    DesktopBar::DesktopBar(
        const theme::Theme &appearance,
        std::string dateFormat,
        std::string timeFormat)
        : appearance{appearance},
          dateFormat{std::move(dateFormat)},
          timeFormat{std::move(timeFormat)} {}

    void DesktopBar::onAttach() {
        setPadding(appearance.getLayout().statusBarPadding);
        clock = create<ui::Text>(ui::Alignment::RIGHTCENTER);
        create<ui::Text>(ui::Alignment::LEFTCENTER, _T("etabli_title"));
        const auto status = create<ui::Text>(ui::Alignment::LEFTCENTER);
        subscribe(TOOL_LAUNCH_FAILED, [status](const auto &event) {
            const auto &failure = event.payload;
            auto message = std::format("{} {}", _T("etabli_launch_failed"), _T(failure.label));
            if (!failure.reason.empty()) {
                message += " — " + failure.reason;
            }
            status->setText(message);
        });
        subscribe(TOOL_LAUNCHED, [status](const auto &) { status->setText({}); });
        subscribe(DESKTOP_DATE_FORMAT_CHANGED, [this](const auto &event) {
            dateFormat = event.payload;
            displayedSecond.reset();
            updateClock();
        });
        subscribe(DESKTOP_TIME_FORMAT_CHANGED, [this](const auto &event) {
            timeFormat = event.payload;
            displayedSecond.reset();
            updateClock();
        });
        subscribe(MainLoop::PROCESS, [this](const auto &) { updateClock(); });
        updateClock();
    }

    void DesktopBar::updateClock() {
        const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
        if (displayedSecond == now) {
            return;
        }

        displayedSecond = now;
        const auto date = desktopLocalTime(now);
        auto formatted = formatDesktopDate(dateFormat, date);
        if (!formatted) {
            formatted = formatDesktopDate(defaultDesktopDateFormat(), date);
        }
        auto time = formatDesktopTime(timeFormat, date);
        if (!time) {
            time = formatDesktopTime(defaultDesktopTimeFormat, date);
        }
        const auto text = std::format("{} {}", formatted.value_or(std::string{}), time.value_or(std::string{}));
        if (clock->getText() != text) {
            clock->setText(text);
        }
    }
}
