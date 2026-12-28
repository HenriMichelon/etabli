export module etabli.edit.ui.settings.keymap;

import std;
import etabli.edit.keymap;
import etabli.ui.core;
import etabli.ui.drop_down_list;
import etabli.ui.text;
import etabli.window_event;

export namespace etabli::edit {
    class KeymapSettingsPage : public ui::Widget {
    public:
        KeymapSettingsPage(KeymapManager &keymap);

        void onAttach() override;
        void onHide() override;

    private:
        KeymapManager &keymap;
        std::shared_ptr<ui::DropDownList> contexts;
        std::shared_ptr<ui::DropDownList> bindings;
        std::shared_ptr<ui::Text> current;
        std::shared_ptr<ui::Text> status;
        std::vector<std::size_t> visibleBindings;
        std::optional<std::size_t> captureIndex;

        void showBindings();
        void showCurrent();
        std::optional<std::size_t> selectedBinding() const;
        bool onCapturedKey(const Key &key);
    };
}
