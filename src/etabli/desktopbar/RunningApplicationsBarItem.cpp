module etabli.app.running_applications_bar_item;

import std;
import etabli.app.theme;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.main_loop;
import etabli.native_window;
import etabli.resources.unique;
import etabli.running_applications;
import etabli.signal_manager;
import etabli.types;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.menu;
import etabli.ui.panel;
import etabli.ui.popup;
import etabli.ui.text;

namespace etabli {
    RunningApplicationsBarItem::RunningApplicationsBarItem(const theme::Theme &appearance) : appearance{appearance} {}

    void RunningApplicationsBarItem::onAttach() {
        setDrawBackground(false);
        applicationsLabel = create<ui::Text>(ui::Alignment::CENTER);
        subscribe(ui::UIEvent::OnClick, id, [this](const auto &) { openApplications(); });
        subscribe(MainLoop::PROCESS, [this](const auto &) {
            const auto now = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
            if (lastUpdate != now) {
                lastUpdate = now;
                updateApplications();
            }
        });
        updateApplications();
    }

    void RunningApplicationsBarItem::onDetach() {
        if (const auto popup = applicationsPopup.lock(); popup && popup->isAttached()) {
            popup->close();
        }
        applicationsPopup.reset();
        lastUpdate.reset();
    }

    void RunningApplicationsBarItem::updateApplications() {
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
            setSize(applicationsLabel->getRequestedWidth() + 2 * padding, applicationsLabel->getRequestedHeight());
            if (auto *parent = getParent()) {
                parent->resizeChildren();
            }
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

    void RunningApplicationsBarItem::populateApplications(ui::MenuBox &menu) const {
        if (!applications || applications->empty()) {
            menu.addItem(
                _T(applications ? "etabli_running_applications_empty" : "etabli_running_applications_unavailable"));
            return;
        }
        for (const auto &application : *applications) {
            menu.addItem(application.name);
        }
    }

    void RunningApplicationsBarItem::openApplications() {
        if (const auto popup = applicationsPopup.lock(); popup && popup->isAttached()) {
            return;
        }
        updateApplications();
        const auto &window = getWindow();
        const auto &button = getRect();
        const auto &origin = window.getRect();
        const auto popup = std::make_shared<ui::PopupMenu>(
            Rect{origin.x + button.x, origin.y + button.y, button.width, button.height},
            [self = weak_from_this()](ui::MenuBox &menu) {
                if (const auto owner = self.lock()) {
                    static_cast<RunningApplicationsBarItem &>(*owner).populateApplications(menu);
                }
            },
            [self = weak_from_this()](int32 index) {
                if (const auto owner = self.lock()) {
                    const auto &listed = static_cast<RunningApplicationsBarItem &>(*owner).applications;
                    if (!listed || index < 0 || static_cast<std::size_t>(index) >= listed->size()) {
                        return;
                    }
                    const auto id = (*listed)[index].id;
                    const auto &nativeWindow = static_cast<RunningApplicationsBarItem &>(*owner).getNativeWindow();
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
