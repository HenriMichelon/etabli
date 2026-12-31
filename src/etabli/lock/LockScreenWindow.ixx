export module etabli.lock.screen_window;

import std;
import etabli.app.theme;
import etabli.ui.form_window;
import etabli.ui.icon_svg;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.ui.text_edit;

export namespace etabli {
    class LockScreenWindow : public ui::FormWindow {
    public:
        LockScreenWindow(
            const theme::Theme &appearance,
            bool french,
            float outputAspect);

        void onAttach() override;
        void setOutputAspect(float aspect);
        void update(
            bool hasPassword,
            bool authenticating,
            bool denied);

    private:
        const theme::Theme &appearance;
        const bool french;
        const theme::LockScreenLayout layout;
        float outputAspect;
        std::shared_ptr<ui::IconSVG> icon;
        std::shared_ptr<ui::Panel> iconGap;
        std::shared_ptr<ui::TextEdit> password;
        std::shared_ptr<ui::Text> status;
    };
}
