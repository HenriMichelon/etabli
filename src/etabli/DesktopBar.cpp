module etabli.app.desktop_bar;

import std;
import etabli.app.applications.events;
import etabli.app.desktop_date_format;
import etabli.app.events;
import etabli.app.theme;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.main_loop;
import etabli.native_window;
import etabli.resources.font;
import etabli.running_applications;
import etabli.signal_manager;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.box;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.menu;
import etabli.ui.panel;
import etabli.ui.popup;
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
        clockPanel = create<ui::Panel>(ui::Alignment::RIGHTCENTER);
        clockPanel->setDrawBackground(false);
        clock = clockPanel->create<ui::Text>(ui::Alignment::RIGHTCENTER);
        clockMetrics.reset();
        displayedSecond.reset();
        applicationsButton = create<ui::Button>(ui::Alignment::RIGHTCENTER);
        applicationsButton->setDrawBackground(false);
        applicationsLabel = applicationsButton->create<ui::Text>(ui::Alignment::CENTER);
        subscribe(ui::UIEvent::OnClick, applicationsButton->id, [this](const auto &) { openApplications(); });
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
        subscribe(APPLICATION_FAVORITES_SAVE_FAILED, [status](const auto &event) {
            status->setText(std::format("{} — {}", _T("etabli_favorites_save_failed"), event.payload));
        });
        subscribe(APPLICATION_FAVORITES_SAVED, [status](const auto &) { status->setText({}); });
        subscribe(TOOL_LAUNCHED, [status](const auto &) { status->setText({}); });
        subscribe(DESKTOP_DATE_FORMAT_CHANGED, [this](const auto &event) {
            dateFormat = event.payload;
            clockMetrics.reset();
            displayedSecond.reset();
            updateClock();
        });
        subscribe(DESKTOP_TIME_FORMAT_CHANGED, [this](const auto &event) {
            timeFormat = event.payload;
            clockMetrics.reset();
            displayedSecond.reset();
            updateClock();
        });
        subscribe(MainLoop::PROCESS, [this](const auto &) { updateClock(); });
        updateClock();
    }

    void DesktopBar::eventAspectRatioChanged() {
        Box::eventAspectRatioChanged();
        displayedSecond.reset();
    }

    void DesktopBar::updateClock() {
        const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
        if (displayedSecond == now) {
            return;
        }

        displayedSecond = now;
        updateApplications();
        const auto date = desktopLocalTime(now);
        auto effectiveDateFormat = dateFormat;
        auto formatted = formatDesktopDate(effectiveDateFormat, date);
        if (!formatted) {
            effectiveDateFormat = defaultDesktopDateFormat();
            formatted = formatDesktopDate(effectiveDateFormat, date);
        }
        auto effectiveTimeFormat = std::string_view{timeFormat};
        auto time = formatDesktopTime(effectiveTimeFormat, date);
        if (!time) {
            effectiveTimeFormat = defaultDesktopTimeFormat;
            time = formatDesktopTime(effectiveTimeFormat, date);
        }
        const auto text = std::format("{} {}", formatted.value_or(std::string{}), time.value_or(std::string{}));
        if (clock->getText() != text) {
            clock->setText(text);
        }
        updateClockWidth(effectiveDateFormat, effectiveTimeFormat, std::to_string(date.tm_year + 1900).size());
    }

    void DesktopBar::updateClockWidth(
        std::string_view effectiveDateFormat,
        std::string_view effectiveTimeFormat,
        std::size_t yearWidth) {
        const auto font = clock->getFont();
        const auto scale = clock->getFontScale();
        const auto aspect = clock->getAspectRatio();
        const auto direction = clock->getEffectiveLayoutDirection();
        const auto metrics = std::tuple{font, scale, aspect, direction, Locale::getLocale(), yearWidth};
        if (clockMetrics == metrics) {
            return;
        }
        clockMetrics = metrics;

        auto width = 0.0f;
        for (const auto &part : desktopClockFormatParts(effectiveDateFormat, effectiveTimeFormat, yearWidth)) {
            auto widest = 0.0f;
            for (const auto &alternative : part) {
                float measuredWidth{}, measuredHeight{};
                font->getSize(alternative, scale, measuredWidth, measuredHeight, direction);
                widest = std::max(widest, measuredWidth);
            }
            width += widest;
        }
        float textWidth{}, textHeight{};
        clock->getSize(textWidth, textHeight);
        clock->setSize(textWidth, textHeight);
        const auto padding = clockPanel->getPadding();
        clockPanel->setSize(
            std::max(width / aspect, textWidth) + 2 * (padding + clockPanel->getHBorder()),
            textHeight + 2 * (padding + clockPanel->getVBorder()));
    }

    void DesktopBar::updateApplications() {
        const auto &nativeWindow = getNativeWindow();
        auto current = getRunningApplications(nativeWindow.handles(), nativeWindow.getAppId());
        const auto changed = applications != current;
        applications = std::move(current);
        const auto count = applications ? applications->size() : 0;
        const auto label = !applications
                               ? _T("etabli_running_applications_unavailable")
                               : std::vformat(
                                     _T(count == 1 ? "etabli_running_application" : "etabli_running_applications"),
                                     std::make_format_args(count));
        if (applicationsLabel->getText() != label) {
            applicationsLabel->setText(label);
            const auto padding = appearance.getLayout().statusBarPadding;
            applicationsButton->setSize(
                applicationsLabel->getRequestedWidth() + 2 * padding,
                applicationsLabel->getRequestedHeight());
            resizeChildren();
        }
        if (const auto popup = applicationsPopup.lock(); changed && popup && popup->isAttached()) {
            auto &menu = *popup->getMenu();
            menu.removeAllItems();
            populateApplications(menu);
            auto &panel = static_cast<ui::Popup &>(*menu.getParent());
            panel.hangFromAnchor(
                menu.getContentWidth() + panel.getPadding() * 2,
                menu.getContentHeight() + panel.getPadding() * 2);
        }
    }

    void DesktopBar::populateApplications(ui::MenuBox &menu) const {
        if (!applications || applications->empty()) {
            menu.addItem(
                _T(applications ? "etabli_running_applications_empty" : "etabli_running_applications_unavailable"));
            return;
        }
        for (const auto &application : *applications) {
            menu.addItem(application.name);
        }
    }

    void DesktopBar::openApplications() {
        if (const auto popup = applicationsPopup.lock(); popup && popup->isAttached()) {
            return;
        }
        updateApplications();
        const auto &window = getWindow();
        const auto &button = applicationsButton->getRect();
        const auto &origin = window.getRect();
        const auto popup = std::make_shared<ui::PopupMenu>(
            Rect{origin.x + button.x, origin.y + button.y, button.width, button.height},
            [self = weak_from_this()](ui::MenuBox &menu) {
                if (const auto owner = self.lock()) {
                    static_cast<DesktopBar &>(*owner).populateApplications(menu);
                }
            },
            [self = weak_from_this()](int32 index) {
                if (const auto owner = self.lock()) {
                    const auto &listed = static_cast<DesktopBar &>(*owner).applications;
                    if (!listed || index < 0 || static_cast<std::size_t>(index) >= listed->size()) {
                        return;
                    }
                    const auto id = (*listed)[index].id;
                    const auto &nativeWindow = static_cast<DesktopBar &>(*owner).getNativeWindow();
                    const auto current = getRunningApplications(nativeWindow.handles(), nativeWindow.getAppId());
                    if (current) {
                        const auto target = std::ranges::find(*current, id, &RunningApplication::id);
                        if (target != current->end()) {
                            target->activate(nativeWindow.getLastInputTimestamp());
                        }
                    }
                }
            });
        popup->inheritStyle(window);
        applicationsPopup = popup;
        window.getNativeWindow().addUiWindow(popup);
    }
}
