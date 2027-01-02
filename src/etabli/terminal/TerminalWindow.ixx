export module etabli.app.terminal_window;

import std;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.ui.floating_window;
import etabli.ui.terminal_panel;
import etabli.ui.tooltip;

export namespace etabli {
    class TerminalWindow final : public ui::FloatingWindow {
    public:
        inline static const WindowStateKey STATE_KEY{"terminal", ""};
        inline static const Event<> OnZoomChanged{};

        TerminalWindow(
            Rect workspace,
            Rect rect,
            const theme::Theme &appearance,
            ui::TooltipManager &tooltips,
            float zoom);

        WindowState getState() const;

    private:
        const theme::Theme &appearance;
        ui::TooltipManager &tooltips;

        float zoom;
        std::shared_ptr<ui::TerminalPanel> terminal;

        void onAttach() override;
        void onDetach() override;
        bool onMouseWheel(
            float x,
            float y,
            bool upward) override;
    };
}
