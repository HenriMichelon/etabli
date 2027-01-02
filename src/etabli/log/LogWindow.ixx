export module etabli.app.log_window;

import std;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.geometry_2d;
import etabli.ui.floating_window;
import etabli.ui.rich_text_area;

export namespace etabli {
    class LogWindow final : public ui::FloatingWindow {
    public:
        inline static const WindowStateKey STATE_KEY{"log", ""};

        LogWindow(
            Rect workspace,
            Rect rect,
            const theme::Theme &appearance,
            std::optional<float> initialScroll);

        WindowState getState() const;

    private:
        const theme::Theme &appearance;
        std::optional<float> initialScroll;
        std::shared_ptr<ui::RichTextArea> view;
        std::size_t historyRevision{};
        std::chrono::steady_clock::time_point nextRefresh{};

        void onAttach() override;
        void refreshLog();
        bool isAtBottom() const;
    };
}
