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
import etabli.window_backend;
import etabli.window_event;

namespace etabli {
    static std::string limitApplicationLabel(const std::string &label) {
        constexpr std::size_t maxCharacters = 40;
        if (label.size() <= maxCharacters) {
            return label;
        }
        const auto boundaries = Font::textBoundaries(label);
        if (boundaries.size() <= maxCharacters + 1) {
            return label;
        }
        return label.substr(0, boundaries[maxCharacters - 1]) + "…";
    }

    static std::string getToplevelTitle(const SessionToplevel &window) {
        if (!window.title.empty()) {
            return limitApplicationLabel(window.title);
        }
        if (!window.appId.empty()) {
            return limitApplicationLabel(window.appId);
        }
        return _T("etabli_session_untitled_window");
    }

    RunningApplicationsBarItem::RunningApplicationsBarItem(const theme::Theme &appearance) : appearance{appearance} {}

    void RunningApplicationsBarItem::onAttach() {
        setDrawBackground(false);
        setPadding(0.0f);
        moveChildrenOnPush = false;
        applicationsLabel = create<ui::Text>(ui::Alignment::CENTER);
        subscribe(ui::UIEvent::OnClick, id, [this](const auto &) { openApplications(); });
        if (getNativeWindow().supportsLayerPopup()) {
            subscribe(ui::UIEvent::OnMouseDown, id, [this](const auto &event) {
                if (event.payload.button == MouseButton::left) {
                    openApplications();
                }
            });
        }
#ifdef _WIN32
        if (auto watch = watchRunningApplicationForeground(getNativeWindow().handles())) {
            subscribe(RUNNING_APPLICATION_FOREGROUND_CHANGED, [this, watch = std::move(watch)](const auto &) {
                lastUpdate = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
                updateApplications();
            });
        }
#endif
        subscribe(MainLoop::PROCESS, [this](const auto &) {
            const auto &native = getNativeWindow();
            if (native.supportsLayerPopup()) {
                if (native.getSessionToplevelRevision() != toplevelRevision) {
                    updateApplications();
                }
                return;
            }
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
        toplevelRevision.reset();
        toplevels.clear();
    }

    void RunningApplicationsBarItem::updateApplications() {
        const auto &nativeWindow = getNativeWindow();
        const auto session = nativeWindow.supportsLayerPopup();
        bool changed;
        std::string label;
        if (session) {
            const auto revision = nativeWindow.getSessionToplevelRevision();
            auto windows = nativeWindow.getSessionToplevels();
            const auto desktop = std::ranges::find_if(windows, [](const SessionToplevel &window) {
                return window.appId == "etabli.show-desktop";
            });
            const auto hasDesktop = desktop != windows.end();
            if (hasDesktop) {
                std::rotate(windows.begin(), desktop, std::next(desktop));
            }
            changed = toplevelRevision.has_value() != revision.has_value() || windows != toplevels;
            toplevelRevision = revision;
            toplevels = std::move(windows);
            const auto firstWindow = toplevels.begin() + hasDesktop;
            const auto active = std::ranges::find(firstWindow, toplevels.end(), true, &SessionToplevel::active);
            label = active == toplevels.end() ? _T("etabli_title") : getToplevelTitle(*active);
        } else {
            auto current = getRunningApplications(nativeWindow.handles(), nativeWindow.getAppId());
            changed = applications != current;
            applications = std::move(current);
            if (applications) {
                const auto active = std::ranges::find(*applications, true, &RunningApplication::active);
                if (active != applications->end()) {
                    label = limitApplicationLabel(active->name);
                } else if (std::ranges::any_of(*applications, &RunningApplication::isShell)) {
                    label = _T("etabli_title");
                } else {
                    const auto count = applications->size();
                    label = std::vformat(
                        _T(count == 1 ? "etabli_running_application" : "etabli_running_applications"),
                        std::make_format_args(count));
                }
            } else {
                label = _T("etabli_running_applications_unavailable");
            }
        }
        if (applicationsLabel->getText() != label) {
            applicationsLabel->setText(label);
            const auto &layout = appearance.getLayout();
            auto *parent = getParent();
            const auto barInset = parent ? parent->getPadding() + parent->getVBorder() : 0.0f;
            const auto buttonHeight = std::max(0.0f, layout.statusBarHeight - 2.0f * barInset);
            setSize(
                applicationsLabel->getRequestedWidth() + 2.0f * (layout.statusBarPadding + getHBorder()),
                buttonHeight);

            const auto font = applicationsLabel->getFont();
            const auto scale = applicationsLabel->getFontScale() * static_cast<float>(font->getFontSize());
            auto bottom = std::numeric_limits<float>::infinity();
            auto top = -bottom;
            for (const auto &glyph : font->shape(label, applicationsLabel->getEffectiveLayoutDirection())) {
                const auto &bounds = font->getGlyphInfo(glyph.index).planeBounds;
                if (bounds.top > bounds.bottom) {
                    bottom = std::min(bottom, bounds.bottom + glyph.yOffset);
                    top = std::max(top, bounds.top + glyph.yOffset);
                }
            }

            const auto contentHeight = std::max(0.0f, getHeight() - 2.0f * getVBorder());
            const auto labelHeight = std::min(applicationsLabel->getRequestedHeight(), contentHeight);
            float offset = 0.0f;
            if (bottom < top) {
                const auto glyphCenter = scale * ((bottom + top) / 2.0f - font->getDescender());
                offset = labelHeight / 2.0f - glyphCenter;
            }
            setChildrenOffset(0.0f, offset);
            if (parent) {
                parent->resizeChildren();
            }
        }
        if (const auto popup = applicationsPopup.lock();
            changed && popup && popup->isAttached() && !popup->isClosing()) {
            auto &menu = *popup->getMenu();
            menu.removeAllItems();
            populateApplications(menu);
            if (session) {
                getNativeWindow().resizeLayerPopup(getPopupSize());
                return;
            }
            auto &panel = static_cast<ui::Popup &>(*menu.getParent());
            panel.hangFromAnchor(
                menu.getContentWidth() + panel.getPadding() * 2,
                menu.getContentHeight() + panel.getPadding() * 2);
        }
    }

    std::vector<std::string> RunningApplicationsBarItem::getLabels() const {
        std::vector<std::string> labels;
        if (getNativeWindow().supportsLayerPopup()) {
            if (toplevels.empty()) {
                return {_T(toplevelRevision ? "etabli_session_windows_empty" : "etabli_session_windows_unavailable")};
            }
            labels.reserve(toplevels.size());
            for (const auto &window : toplevels) {
                auto title = getToplevelTitle(window);
                labels.push_back(
                    window.active ? std::vformat(_T("etabli_session_active_window"), std::make_format_args(title))
                                  : std::move(title));
            }
        } else {
            if (!applications || applications->empty()) {
                return {
                    _T(applications ? "etabli_running_applications_empty" : "etabli_running_applications_unavailable")};
            }
            labels.reserve(applications->size());
            for (const auto &application : *applications) {
                auto label = limitApplicationLabel(application.name);
                labels.push_back(
                    application.active ? std::vformat(_T("etabli_session_active_window"), std::make_format_args(label))
                                       : std::move(label));
            }
        }
        return labels;
    }

    void RunningApplicationsBarItem::populateApplications(ui::MenuBox &menu) const {
        for (const auto &label : getLabels()) {
            menu.addItem(label);
        }
    }

    WindowSize RunningApplicationsBarItem::getPopupSize() const {
        const auto font = getFont();
        float width = 0.0f;
        float height = 0.0f;
        const auto padding = ui::Menu::DEFAULT_ITEM_PADDING * 2.0f;
        for (const auto &label : getLabels()) {
            const auto size = font->getSize(label, getFontScale());
            width = std::max(width, size.x + padding * 2.0f);
            height += size.y + padding + 1.0f;
        }
        const auto inset = appearance.getLayout().statusBarPadding * 2.0f;
        return {
            static_cast<int>(std::clamp(std::ceil(width + inset), 1.0f, 65535.0f)),
            static_cast<int>(std::clamp(std::ceil(height + inset), 1.0f, 65535.0f)),
        };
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
                if (const auto owner = self.lock(); owner && index >= 0) {
                    auto &item = static_cast<RunningApplicationsBarItem &>(*owner);
                    auto &native = item.getNativeWindow();
                    const auto row = static_cast<std::size_t>(index);
                    if (native.supportsLayerPopup()) {
                        if (row < item.toplevels.size()) {
                            native.activateSessionToplevel(item.toplevels[row].id);
                        }
                        return;
                    }
                    if (!item.applications || row >= item.applications->size()) {
                        return;
                    }
                    const auto id = (*item.applications)[row].id;
                    if (const auto current = getRunningApplications(native.handles(), native.getAppId())) {
                        const auto target = std::ranges::find(*current, id, &RunningApplication::id);
                        if (target != current->end()) {
                            target->activate(native.getLastInputTimestamp());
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

        popup->useNativeSurface();
        native.showLayerPopup(popup, anchor, getPopupSize());
    }
}
