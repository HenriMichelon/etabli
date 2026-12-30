export module etabli.app.keymap_window;

import std;
import etabli.app.settings_window;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.ui.drop_down_list;
import etabli.ui.text;
import etabli.window_event;

export namespace etabli {
    class KeymapWindow : public SettingsWindow {
    public:
        KeymapWindow(
            Rect workspace,
            Rect rect,
            std::string selection,
            const theme::Theme &appearance);
        void onAttach() override;
        void onLostFocus() override;
        bool capture(const Key &key);
        bool isCapturing() const { return captureIndex.has_value(); }
        std::string getSelection() const;

    private:
        std::string restoredSelection;
        std::shared_ptr<ui::DropDownList> contexts;
        std::shared_ptr<ui::DropDownList> bindings;
        std::shared_ptr<ui::Text> current;
        std::shared_ptr<ui::Text> status;
        std::vector<std::size_t> visibleBindings;
        std::optional<std::size_t> captureIndex;

        void showBindings();
        void showCurrent();
        std::optional<std::size_t> selectedBinding() const;
    };
}
