module etabli.app.logout_dialog;

import std;
import etabli.app.events;
import etabli.app.session_actions;
import etabli.app.theme;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.confirm_dialog;
import etabli.ui.core;
import etabli.ui.desktop_icon;
import etabli.ui.dialog_box;
import etabli.ui.event;
import etabli.ui.modal_dialog;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.utils;
import etabli.window_event;

namespace etabli {
    namespace {
        void setStatus(
            ui::Text &status,
            const std::string &message,
            float fontScale) {
            status.setFontScale(fontScale);
            status.setText(message);
            const auto &content = *status.getParent();
            const auto availableWidth = content.getWidth() - 2 * content.getPadding();
            const auto textWidth = status.getRequestedWidth();
            if (availableWidth > 0.0f && textWidth > availableWidth) {
                status.setFontScale(fontScale * availableWidth / textWidth);
            }
        }
    }

    LogoutDialog::LogoutDialog(const theme::Theme &appearance)
        : ui::ModalDialog{
              _T("etabli_logout"),
              {},
              appearance.getLogoutDialogSize().width,
              appearance.getLogoutDialogSize().height},
          appearance{appearance} {
        setCloseButtonVisible(true);
    }

    void LogoutDialog::_eventAttach() {
        ui::ModalDialog::_eventAttach();
        auto &dialog = getDialog();
        dialog.setCloseAction([this] { requestClose(); });
        dialog.setTitleSeparatorVisible(false);
        dialog.setButtonBarVisible(false);
        auto &content = dialog.getContent();
        status = content.create<ui::Text>(ui::Alignment::BOTTOM, _T("etabli_logout_loading"));
    }

    bool LogoutDialog::onKeyDown(KeyCode key) {
        if (key == KeyCode::escape) {
            requestClose();
            return true;
        }
        return ui::ModalDialog::onKeyDown(key);
    }

    void LogoutDialog::requestClose() {
        if (!busy) {
            ctx().events.push(CANCEL_LOGOUT);
        }
    }

    std::optional<int> LogoutDialog::setActions(
        std::vector<SessionAction> actions,
        bool nativePopup) {
        std::vector<SessionActionAppearance> orderedActions;
        for (const auto &entry : sessionActionAppearance) {
            if (std::ranges::find(actions, entry.action) != actions.end()) {
                orderedActions.push_back(entry);
            }
        }

        auto &content = getDialog().getContent();
        const auto statusHeight = status->getRequestedHeight();
        status->setText(orderedActions.empty() ? _T("etabli_logout_unavailable") : std::string{});
        const auto aspect = getAspectRatio();
        const auto side = appearance.getLogoutActionSide();
        const auto width = side / aspect;
        const auto spacing = appearance.getLogoutActionSpacing();
        const auto padding = spacing / aspect;
        const auto iconSize = appearance.getLogoutActionIconSize();
        const auto columnCount = static_cast<std::size_t>(
            std::clamp(std::floor((content.getWidth() - padding) / (width + padding + 1)), 1.0f, 3.0f));
        const auto rowCount = (orderedActions.size() + columnCount - 1) / columnCount;
        const auto rowHeight = side + 2 * padding;
        const auto rowWidth = [width, padding](std::size_t count) { return count * (width + padding + 1) + padding; };
        const auto gridWidth = rowWidth(std::min(columnCount, orderedActions.size()));
        const auto gridHeight = rowCount * (rowHeight + 1);
        const auto bounds = getRect();
        const auto chromeWidth = bounds.width - content.getWidth();
        const auto chromeHeight = bounds.height - content.getHeight();
        const auto margins = 2 * content.getPadding();
        const auto contentWidth = orderedActions.empty() ? status->getRequestedWidth() : gridWidth;
        const auto dialogWidth = nativePopup ? bounds.width : contentWidth + chromeWidth + margins;
        const auto dialogHeight = gridHeight + statusHeight + chromeHeight + 2 * margins + spacing;
        content.getParent()->setSize(dialogWidth, dialogHeight);
        const auto popupHeight = nativePopup ? std::optional{static_cast<int>(
                                                   std::clamp(std::ceil(dialogHeight), 1.0f, 65535.0f))}
                                             : std::nullopt;
        if (!nativePopup) {
            setRect(
                {bounds.x + (bounds.width - dialogWidth) / 2,
                 bounds.y + (bounds.height - dialogHeight) / 2,
                 dialogWidth,
                 dialogHeight});
        }

        if (orderedActions.empty()) {
            return popupHeight;
        }

        const auto grid = content.create<ui::Panel>(ui::Alignment::CENTER);
        grid->setDrawBackground(false);
        grid->setSize(gridWidth, gridHeight);
        const auto buttonResource = std::format("width={};height={}", width, side);
        const auto iconResource = std::format("width={};height={}", iconSize / aspect, iconSize);
        const auto icons = getResourceDirectory() / "icons";

        for (std::size_t first = 0; first < orderedActions.size(); first += columnCount) {
            const auto count = std::min(columnCount, orderedActions.size() - first);
            const auto row = grid->create<ui::Panel>(ui::Alignment::TOPCENTER);
            row->setDrawBackground(false);
            row->setPadding(padding);
            row->setSize(rowWidth(count), rowHeight);

            for (const auto &style : std::span{orderedActions}.subspan(first, count)) {
                const auto button = row->create<ui::DesktopIcon>(
                    buttonResource,
                    ui::Alignment::LEFTCENTER,
                    std::nullopt,
                    ui::DesktopIcon::Presentation::BUTTON);
                button->setContent(
                    _T(style.label),
                    (icons / style.icon).string(),
                    iconResource,
                    appearance.getLogoutActionLabelScale(),
                    spacing);
                buttons.push_back(button);
                subscribe(ui::DesktopIcon::ACTIVATED, button->id, [this, action = style.action](const auto &) {
                    if (!busy) {
                        ctx().events.push(REQUEST_SESSION_ACTION, action);
                    }
                });
            }
        }
        return popupHeight;
    }

    void LogoutDialog::setBusy() {
        busy = true;
        for (const auto &button : buttons) {
            button->setEnabled(false);
        }
        setStatus(*status, _T("etabli_logout_pending"), appearance.getFontScale());
    }

    void LogoutDialog::showError(const std::string &details) {
        busy = false;
        for (const auto &button : buttons) {
            button->setEnabled(true);
        }
        setStatus(*status, _T("etabli_logout_failed"), appearance.getFontScale());
        if (!details.empty()) {
            const auto confirmation = std::make_shared<ui::ConfirmDialog>(
                _T("etabli_logout_failed"),
                details,
                std::vector<std::string>{_T("etabli_logout_close")});
            confirmation->setOnClose([weak = std::weak_ptr{confirmation}](auto) {
                if (const auto dialog = weak.lock()) {
                    dialog->close();
                }
            });
            confirmation->add(static_cast<const ui::Window &>(*this));
            confirmation->show();
        }
    }

}
