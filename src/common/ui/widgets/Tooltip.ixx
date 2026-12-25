module;
#include <memory>
export module etabli.ui.tooltip;

import std;
import etabli.context;
import etabli.event_manager;
import etabli.timers;
import etabli.ui.box;
import etabli.ui.core;
import etabli.ui.popup;

export namespace etabli::ui {

    /**
     * %A Popup displaying a short help text in a Box
     */
    class Tooltip : public Popup {
    public:
        //! Default space between the borders of the tooltip & its text
        static constexpr float DEFAULT_TEXT_PADDING{4.0f};

        /**
         * Creates a tooltip.
         * @param text Text to display (can have multiple lines).
         * @param x X position of the anchor relative to the parent's origin.
         * @param y Y position of the ancho, relative to the parent's origin.
         */
        Tooltip(
            const std::string &text = "",
            float x = 0,
            float y = 0);

        /**
         * Returns the displayed text.
         */
        const auto &getText() const { return text; }

        /**
         * Changes the displayed text and resizes the tooltip.
         */
        void setText(const std::string &text);

        /**
         * Returns the space between the borders of the tooltip & its text.
         */
        auto getTextPadding() const { return textPadding; }

        /**
         * Changes the space between the borders of the tooltip and its text
         */
        void setTextPadding(float padding);

        /**
         * Sets the UI resources of the widgets created by the tooltip.
         * @param resBox Resource for the background box.
         * @param resText Resource for the lines of text.
         */
        void setResources(
            const std::string &resBox = "",
            const std::string &resText = "");

        void onAttach() override;

    private:
        std::string text;
        float textPadding{DEFAULT_TEXT_PADDING};
        std::string textResource;
        std::shared_ptr<Box> box;
        std::shared_ptr<Widget> content;

        void rebuild();
    };

    /**
        Fullscreen tooltips helper
     */
    class TooltipManager {
    public:
        static constexpr auto TIME_BEFORE_SHOW{1.0f};

        TooltipManager(NativeWindow &nativeWindow);

        using TextProvider = std::function<std::string()>;

        std::shared_ptr<Tooltip> add(
            const std::shared_ptr<Widget> &parent,
            const std::string &text = "",
            bool below = false);

        std::shared_ptr<Tooltip> add(
            const std::shared_ptr<Widget> &parent,
            TextProvider provider,
            bool below = false);

        void setResources(
            const std::string &resBox = "",
            const std::string &resText = "");

        void remove(const std::shared_ptr<Tooltip> &tooltip);

    private:
        std::shared_ptr<Window> screen;
        EventSubscriptions events;
        std::shared_ptr<Timer> timerShow;
        std::shared_ptr<Tooltip> current;
        std::string defaultBoxRes;
        std::string defaultTextRes;
    };

}
