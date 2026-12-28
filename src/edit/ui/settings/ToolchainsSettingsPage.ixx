export module etabli.edit.ui.settings.toolchains;
import std;
import etabli.edit.project_preferences;
import etabli.ui.core;
export namespace etabli::edit {
    class ToolchainsSettingsPage : public ui::Widget {
    public:
        ToolchainsSettingsPage(
            CMakeToolchain toolchain,
            std::function<bool(const CMakeToolchain &)> apply);
        void onAttach() override;

    private:
        CMakeToolchain toolchain;
        std::function<bool(const CMakeToolchain &)> apply;
    };
}
