module etabli.app.terminal_window;

import std;
import etabli.app.events;
import etabli.app.storage_devices;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.box;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.floating_window;
import etabli.ui.icon;
import etabli.ui.icon_svg;
import etabli.ui.key_chord;
import etabli.ui.panel;
import etabli.ui.scroll_bar;
import etabli.ui.terminal_panel;
import etabli.ui.tooltip;
import etabli.window_event;

namespace etabli {
    TerminalWindow::TerminalWindow(
        Rect workspace,
        Rect rect,
        const theme::Theme &appearance,
        ui::TooltipManager &tooltips)
        : FloatingWindow{
              ui::FloatingWindowConfiguration{
                  .title = _T("etabli_terminal"),
                  .initialRect = rect,
                  .workspace = workspace,
                  .minimumWidth = appearance.getLayout().categoryMinimumSize.width,
                  .minimumHeight = appearance.getLayout().categoryMinimumSize.height,
              },
              appearance.createWorkbenchWindowStyle()},
          appearance{appearance},
          tooltips{tooltips} {
        setDefaultKeyboardCloseEnabled(false);
    }

    void TerminalWindow::onAttach() {
        FloatingWindow::onAttach();
        getContent().create<ui::TerminalPanel>(
            ui::Alignment::FILL,
            ui::TerminalStyle{
                .font = appearance.getListFont(),
                .fontScale = appearance.getFontScale(),
                .tabPadding = appearance.getLayout().statusBarPadding,
            },
            tooltips,
            ui::TerminalPanelOptions{
                .createToolbar =
                    [this](ui::Widget &parent) {
                        const auto bar = parent.create<ui::Box>(
                            appearance.getDirectoryToolbarResource(),
                            ui::Alignment::TOP);
                        bar->setDrawBackground(false);
                        return bar;
                    },
                .createIconButton =
                    [this](const std::string &name) {
                        auto button = std::make_shared<ui::Button>();
                        const auto size = appearance.getLayout().statusBarHeight;
                        button->setSize(size, size);
                        const auto path = appearance.iconPath(name).generic_u8string();
                        const auto icon = button->create<ui::IconSVG>(
                            appearance.getQuitIconResource(),
                            ui::Alignment::CENTER,
                            std::string{path.begin(), path.end()},
                            0.0f);
                        icon->setScale(appearance.getIconScale());
                        return button;
                    },
                .getWorkingDirectory = [](const ui::Widget &) { return getHomeDirectory(); },
                .tabNavigationStep =
                    [](const Key &key) {
                        if (key.modifiers.ctrl && !key.modifiers.shift && !key.modifiers.alt && !key.modifiers.super) {
                            if (key.code == KeyCode::pageUp) {
                                return -1;
                            }
                            if (key.code == KeyCode::pageDown) {
                                return 1;
                            }
                        }
                        return 0;
                    },
                .onStartFailed =
                    [this](const ui::Widget &, const std::string &message) {
                        ctx().events.push(SHOW_ERROR_DIALOG, {_T("etabli_terminal"), message, weak_from_this()});
                    },
                .externalScrollBar = getScrollBar(),
                .newTabShortcut = KeyChord{U'T', {.ctrl = true, .shift = true}},
                .toolbarButtonResource = appearance.getDirectoryButtonResource(),
            });
    }

    WindowState TerminalWindow::getState() const { return {.rect = getRect()}; }
}
