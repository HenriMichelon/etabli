export module etabli.app.desktop_bar;

import std;
import etabli.app.theme;
import etabli.ui.box;
import etabli.ui.text;

export namespace etabli {

    class DesktopBar : public ui::Box {
    public:
        DesktopBar(
            const theme::Theme &appearance,
            std::string dateFormat,
            std::string timeFormat);

    protected:
        void onAttach() override;

    private:
        const theme::Theme &appearance;
        std::string dateFormat;
        std::string timeFormat;
        std::shared_ptr<ui::Text> clock;
        std::optional<std::chrono::sys_seconds> displayedSecond;

        void updateClock();
    };
}
