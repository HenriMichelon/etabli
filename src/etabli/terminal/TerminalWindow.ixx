export module etabli.app.terminal_window;

import std;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.geometry_2d;
import etabli.ui.floating_window;
import etabli.ui.tooltip;

export namespace etabli {
    class TerminalWindow final : public ui::FloatingWindow {
    public:
        inline static const WindowStateKey STATE_KEY{"terminal", ""};

        TerminalWindow(
            Rect workspace,
            Rect rect,
            const theme::Theme &appearance,
            ui::TooltipManager &tooltips);

        WindowState getState() const;

    private:
        const theme::Theme &appearance;
        ui::TooltipManager &tooltips;

        void onAttach() override;
    };
}
