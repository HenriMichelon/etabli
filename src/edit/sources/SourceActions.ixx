export module etabli.edit.sources.actions;

import std;
import etabli.types;

export namespace etabli::edit {
    struct SourceAction {
        std::string icon;
        std::string labelKey;
        std::vector<std::string_view> extensions;
        void (*run)(
            unique_id windowId,
            const std::filesystem::path &path);
    };

    std::span<const SourceAction> getSourceActions();
    void openSourceBrowserLink(
        unique_id windowId,
        std::string_view url);
}
