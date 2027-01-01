export module etabli.app.volumes_settings_window;

import std;
import etabli.app.settings_window;
import etabli.app.storage_devices;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.ui.check_box;

export namespace etabli {
    class VolumesSettingsWindow : public SettingsWindow {
    public:
        VolumesSettingsWindow(
            Rect workspace,
            Rect rect,
            const theme::Theme &appearance);
        void setVolumes(
            const std::vector<StorageDevice> &volumes,
            const std::map<
                std::string,
                bool> &visibility);
        void setVolumeVisible(
            const std::string &id,
            bool visible);
        float getScrollPosition() const;
        void setScrollPosition(float position);

    protected:
        void onAttach() override;

    private:
        std::map<std::string, std::weak_ptr<ui::CheckBox>> checks;

        void updateScrollRange();
    };
}
