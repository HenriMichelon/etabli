module etabli.app.authentication_dialog;

#ifdef ETABLI_POLKIT_AGENT
import std;
import etabli.app.authentication_agent;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.drop_down_list;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.ui.text_edit;
import etabli.utils;
import etabli.window_event;

namespace etabli {
    AuthenticationDialog::AuthenticationDialog(
        AuthenticationAgent &agent,
        const AuthenticationRequest &request,
        const theme::Theme &appearance,
        Rect workspace)
        : ui::FloatingWindow{
              ui::FloatingWindowConfiguration{
                  .title = _T("etabli_authentication"),
                  .initialRect =
                      {workspace.x,
                       workspace.y,
                       appearance.getAuthenticationDialogSize().width,
                       appearance.getAuthenticationDialogSize().height},
                  .workspace = workspace,
                  .resizable = false},
              appearance.createWorkbenchWindowStyle(getResourceDirectory() / "icons")},
          agent{agent},
          view{request},
          appearance{appearance} {
        setDefaultKeyboardCloseEnabled(false);
    }

    void AuthenticationDialog::onAttach() {
        ui::FloatingWindow::onAttach();
        auto &content = getContent();
        const auto row = std::format("height={}", appearance.getSettingsFieldHeight());
        const auto buttonStyle = std::format("width={}", appearance.getAuthenticationButtonWidth());
        content.create<ui::Text>(row, ui::Alignment::TOP, view.message);
        const auto singleIdentity = view.identities.size() == 1;
        identities = content.create<ui::DropDownList>(
            row,
            ui::Alignment::TOP,
            view.identities,
            singleIdentity ? 0 : ui::DropDownList::NO_ITEM);
        identities->setPlaceHolder(_T("etabli_authentication_choose_account"));
        prompt = content.create<ui::Text>(row, ui::Alignment::TOP);
        response = content.create<ui::TextEdit>(
            std::format("{};{}", appearance.getDirectoryInputResource(), row),
            ui::Alignment::TOP);
        status = content.create<ui::Text>(row, ui::Alignment::TOP);

        auto buttons = content.create<ui::Panel>(row, ui::Alignment::BOTTOM);
        buttons->setDrawBackground(false);
        const auto cancel = buttons->create<ui::Button>(buttonStyle, ui::Alignment::RIGHT);
        cancel->create<ui::Text>(ui::Alignment::CENTER, _T("etabli_authentication_cancel"));
        action = buttons->create<ui::Button>(buttonStyle, ui::Alignment::RIGHT);
        actionLabel = action->create<ui::Text>(ui::Alignment::CENTER);
        subscribe(ui::UIEvent::OnClick, cancel->id, [this](const auto &) { agent.cancel(view.id); });
        subscribe(ui::UIEvent::OnClick, action->id, [this](const auto &) { submit(); });
        subscribe(ui::UIEvent::OnSelectItem, identities->id, [this](const auto &event) {
            const auto index = event.payload.index;
            if (index >= 0 && (view.stage == AuthenticationRequest::Stage::CHOOSE ||
                               view.stage == AuthenticationRequest::Stage::FAILED)) {
                agent.selectIdentity(view.id, static_cast<std::size_t>(index));
            }
        });
        subscribe(ui::UIEvent::OnClose, id, [this](const auto &) { agent.cancel(view.id); });
        updateControls();
        if (singleIdentity && view.stage == AuthenticationRequest::Stage::CHOOSE) {
            agent.selectIdentity(view.id, 0);
        }
    }

    void AuthenticationDialog::onDetach() {
        if (response) {
            response->setText("");
        }
        ui::FloatingWindow::onDetach();
    }

    bool AuthenticationDialog::onKeyDown(KeyCode key) {
        if (key == KeyCode::escape) {
            agent.cancel(view.id);
            return true;
        }
        if (key == KeyCode::enter || key == KeyCode::keypadEnter) {
            submit();
            return true;
        }
        return ui::FloatingWindow::onKeyDown(key);
    }

    void AuthenticationDialog::update(const AuthenticationRequest &request) {
        const auto changed = view.revision != request.revision;
        if (changed || view.status != request.status) {
            view = request;
            if (changed) {
                updateControls();
            } else {
                status->setText(view.status);
            }
        }
    }

    void AuthenticationDialog::updateControls() {
        using Stage = AuthenticationRequest::Stage;
        const auto promptActive = view.stage == Stage::PROMPT;
        const auto failed = view.stage == Stage::FAILED;
        response->setText("");
        response->setPasswordMode(!view.echo);
        response->setEnabled(promptActive);
        if (promptActive) {
            response->setFocus();
        }
        identities->setEnabled(view.identities.size() > 1 && (view.stage == Stage::CHOOSE || failed));
        prompt->setText(view.prompt);
        status->setText(
            view.status.empty() && view.stage == Stage::FAILED ? _T("etabli_authentication_failed") : view.status);
        action->setEnabled(promptActive || failed);
        action->setVisible(promptActive || failed);
        actionLabel->setText(_T(failed ? "etabli_authentication_retry" : "etabli_authentication_submit"));
    }

    void AuthenticationDialog::submit() {
        switch (view.stage) {
        case AuthenticationRequest::Stage::FAILED:
            if (const auto index = identities->getSelectedIndex(); index >= 0) {
                agent.selectIdentity(view.id, static_cast<std::size_t>(index));
            }
            break;
        case AuthenticationRequest::Stage::PROMPT: {
            auto value = response->getText();
            response->setText("");
            agent.respond(view.id, view.revision, value.c_str());
            volatile char *bytes = value.data();
            for (std::size_t index = 0; index < value.size(); ++index) {
                bytes[index] = 0;
            }
            break;
        }
        case AuthenticationRequest::Stage::CHOOSE:
        case AuthenticationRequest::Stage::WAITING:
            break;
        }
    }
}
#endif
