module etabli.app.desktop_bar;

import std;
import etabli.app.applications.events;
import etabli.app.date_time_bar_item;
import etabli.app.desktop_bar_item;
import etabli.app.events;
import etabli.app.logout_bar_item;
import etabli.app.running_applications_bar_item;
import etabli.app.session_actions;
import etabli.app.theme;
import etabli.event_manager;
import etabli.locale;
import etabli.resources.font;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.text;

namespace etabli {
    DesktopBar::DesktopBar(
        const theme::Theme &appearance,
        std::string dateFormat,
        std::string timeFormat,
        DesktopBarConfiguration configuration,
        bool localSession)
        : appearance{appearance},
          dateFormat{std::move(dateFormat)},
          timeFormat{std::move(timeFormat)},
          configuration{configuration},
          localSession{localSession} {}

    void DesktopBar::onAttach() {
        setLayoutDirection(TextDirection::LTR);
        setPadding(appearance.getLayout().statusBarPadding);
        items.clear();
        updateItems();
        create<ui::Text>(ui::Alignment::LEFTCENTER, _T("etabli_title"));
        status = create<ui::Text>(ui::Alignment::LEFTCENTER);
        subscribe(TOOL_LAUNCH_FAILED, [status = status](const auto &event) {
            const auto &failure = event.payload;
            auto message = std::format("{} {}", _T("etabli_launch_failed"), _T(failure.label));
            if (!failure.reason.empty()) {
                message += " — " + failure.reason;
            }
            status->setText(message);
        });
        subscribe(APPLICATION_FAVORITES_SAVE_FAILED, [status = status](const auto &event) {
            status->setText(std::format("{} — {}", _T("etabli_favorites_save_failed"), event.payload));
        });
        subscribe(APPLICATION_FAVORITES_SAVED, [status = status](const auto &) { status->setText({}); });
        subscribe(TOOL_LAUNCHED, [status = status](const auto &) { status->setText({}); });
        subscribe(DESKTOP_DATE_FORMAT_CHANGED, [this](const auto &event) { dateFormat = event.payload; });
        subscribe(DESKTOP_TIME_FORMAT_CHANGED, [this](const auto &event) { timeFormat = event.payload; });
        subscribe(DESKTOP_BAR_CONFIGURATION_CHANGED, [this](const auto &event) {
            configuration.items = event.payload.items;
            configuration.enabledItems = event.payload.enabledItems;
            updateItems();
        });
        subscribe(DESKTOP_SESSION_ACTIONS_CHANGED, [this](const auto &event) {
            configuration.sessionActions = event.payload;
            updateItems();
        });
    }

    void DesktopBar::setAvailableSessionActions(SessionActionSelection actions) {
        if (availableSessionActions != actions) {
            availableSessionActions = actions;
            updateItems();
        }
    }

    void DesktopBar::setStatus(const std::string &message) { status->setText(message); }

    void DesktopBar::updateItems() {
        for (const auto &item : items) {
            remove(item);
        }
        items.clear();
        for (const auto item : configuration.items) {
            if (!configuration.enabled(item)) {
                continue;
            }

            std::shared_ptr<ui::Widget> widget;
            switch (item) {
            case DesktopBarItem::RUNNING_APPLICATIONS:
                widget = std::make_shared<RunningApplicationsBarItem>(appearance);
                break;
            case DesktopBarItem::DATE_TIME:
                widget = std::make_shared<DateTimeBarItem>(dateFormat, timeFormat);
                break;
            case DesktopBarItem::LOGOUT: {
                auto actions = configuration.sessionActions;
                if (localSession) {
                    actions.reset();
                    actions.set(static_cast<std::size_t>(SessionAction::LOGOUT));
                } else if (availableSessionActions) {
                    actions &= *availableSessionActions;
                }
                if (actions.none()) {
                    continue;
                }
                widget = std::make_shared<LogoutBarItem>(appearance, actions);
                break;
            }
            }
            items.push_back(addAfter(widget, nullptr, ui::Alignment::RIGHTCENTER));
        }
    }
}
