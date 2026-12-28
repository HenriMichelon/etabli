export module etabli.edit.file_actions;

import std;
import etabli.edit.events;
import etabli.event_subscriptions;
import etabli.ui.core;

export namespace etabli::edit {
    class FileActions {
    public:
        FileActions(ui::Window &owner);
        void setProjectRoot(const std::filesystem::path &root);

    private:
        ui::Window &owner;
        EventSubscriptions subscriptions;
        std::filesystem::path projectRoot;

        void requestName(const FileActionRequest &request) const;
        void confirmRemoval(const std::vector<std::filesystem::path> &selection) const;
        void duplicateFile(const std::filesystem::path &path) const;
    };
}
