export module etabli.edit.ui.panel.rest;

import std;
import etabli.edit.events;
import etabli.edit.rest.history;
import etabli.edit.rest.request;
import etabli.edit.rest.sequence;
import etabli.edit.sources.source_editor_widget;
import etabli.edit.ui.theme;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.drop_down_list;
import etabli.ui.tooltip;

export namespace etabli::edit {
    class RestPanel : public ui::Widget {
    public:
        RestPanel(
            const Theme &theme,
            ui::TooltipManager &tooltips,
            std::filesystem::path root);

        void onAttach() override;
        void onDetach() override;
        void run(const RestRunRequest &request);

    private:
        const Theme &theme;
        ui::TooltipManager &tooltips;
        std::filesystem::path root;
        std::filesystem::path activeFile;
        std::map<std::filesystem::path, HttpVariables> cachedResponses;
        HttpVariables localVariables;
        std::vector<RestHistoryEntry> history;
        std::vector<HttpStepResult> steps;
        std::future<HttpRunResult> pending;
        std::jthread worker;
        std::shared_ptr<TextEditor> output;
        std::shared_ptr<ui::DropDownList> stepSelector;
        std::shared_ptr<ui::DropDownList> historySelector;
        std::shared_ptr<ui::Button> cancel;
        std::size_t selectedStep{};
        bool raw{};

        void poll();
        void refreshHistory();
        void showStep();
        void editVariables();
    };
}
