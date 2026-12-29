module etabli.app.running_applications_bar_item;

import std;
import etabli.app.theme;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.main_loop;
import etabli.native_window;
import etabli.resources.unique;
import etabli.resources.font;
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
import etabli.window_event;

namespace etabli {
    RunningApplicationsBarItem::RunningApplicationsBarItem(const theme::Theme &appearance) : appearance{appearance} {}

    void RunningApplicationsBarItem::onAttach() {
        setDrawBackground(false);
        applicationsLabel = create<ui::Text>(ui::Alignment::CENTER);
        subscribe(ui::UIEvent::OnClick, id, [this](const auto &) { openApplications(); });
        if (getNativeWindow().supportsLayerPopup()) {
            subscribe(ui::UIEvent::OnMouseDown, id, [this](const auto &event) {
                if (event.payload.button == MouseButton::left) {
                    openApplications();
                }
            });
        }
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
            if (nativeWindow.supportsLayerPopup()) {
                popup->close();
                return;
            }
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
        const Rect anchor{origin.x + button.x, origin.y + button.y, button.width, button.height};
        const auto popup = std::make_shared<ui::PopupMenu>(
            anchor,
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
        auto &native = window.getNativeWindow();
        if (!native.supportsLayerPopup()) {
            native.addUiWindow(popup);
            return;
        }

        const auto font = getFont();
        float width = 0.0f;
        float height = 0.0f;
        const auto measure = [&](const std::string &label) {
            const auto size = font->getSize(label, getFontScale());
            const auto padding = ui::Menu::DEFAULT_ITEM_PADDING * 2.0f;
            width = std::max(width, size.x + padding * 2.0f);
            height += size.y + padding + 1.0f;
        };
        if (applications && !applications->empty()) {
            for (const auto &application : *applications) {
                measure(application.name);
            }
        } else {
            measure(_T(applications ? "etabli_running_applications_empty" : "etabli_running_applications_unavailable"));
        }
        const auto inset = appearance.getLayout().statusBarPadding * 2.0f;
        const WindowSize size{
            static_cast<int>(std::clamp(std::ceil(width + inset), 1.0f, 65535.0f)),
            static_cast<int>(std::clamp(std::ceil(height + inset), 1.0f, 65535.0f)),
        };
        popup->useNativeSurface();
        native.showLayerPopup(popup, anchor, size);
    }
}
