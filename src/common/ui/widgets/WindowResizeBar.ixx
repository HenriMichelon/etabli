export module etabli.ui.window_resize_bar;

import std;
import etabli.event_manager;
import etabli.resources.svg;
import etabli.ui.icon_svg;
import etabli.ui.panel;
import etabli.ui.resize_grip;
import etabli.ui.text;

export namespace etabli::ui {
    struct WindowResizeBarStyle {
        std::string backgroundResource;
        std::string gripResource;
        std::string gripIconResource;
        std::shared_ptr<SVG> gripIcon;
        float summaryPadding{};
        bool controlsUsePixels{};
    };

    class WindowResizeBar : public Panel {
    public:
        static const Event<float> OnHeightChanged;

        WindowResizeBar(WindowResizeBarStyle style);

        void onAttach() override;
        void onDetach() override;
        void eventAspectRatioChanged() override;
        float getPreferredHeight() const;
        bool containsGrip(
            float x,
            float y) const;
        void setSummary(const std::string &text);

    private:
        WindowResizeBarStyle style;
        std::shared_ptr<ResizeGrip> grip;
        std::shared_ptr<IconSVG> glyph;
        std::shared_ptr<Text> summary;
        float barHeight{};
        float gripSize{};
        float iconSize{};
        float preferredHeight{};

        void updateSize();
    };
}
