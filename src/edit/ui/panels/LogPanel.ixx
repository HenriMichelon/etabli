export module etabli.edit.ui.panel.log;

import std;
import etabli.edit.events;
import etabli.edit.sources.lsp_types;
import etabli.edit.ui.theme;
import etabli.ui.core;
import etabli.ui.panel;
import etabli.ui.rich_text_area;
import etabli.ui.tooltip;
import etabli.window_event;

export namespace etabli::edit {
    struct LogPanelEntry {
        LogMessage message;
        std::optional<SymbolLocation> location;
    };

    class LogPanel : public ui::Panel {
    public:
        LogPanel(
            const Theme &theme,
            ui::TooltipManager &tooltips,
            bool listenToApplicationLog = true);

        void append(
            const LogMessage &message,
            std::optional<SymbolLocation> location = {});
        void setOnSourceLink(std::function<void(const SymbolLocation &)> callback);
        void setOnHiddenLine(std::function<void()> callback);
        void onAttach() override;
        void onDetach() override;
        void onShow() override;
        bool onShortcutKey(
            const Key &key,
            const ui::Widget &focusedWidget) override;

    private:
        static constexpr std::size_t HISTORY_LIMIT{1000};

        const Theme &theme;
        ui::TooltipManager &tooltips;
        bool listenToApplicationLog;
        std::deque<LogPanelEntry> messages;
        std::size_t firstLineId{};
        bool refreshQueued{};
        std::shared_ptr<ui::RichTextArea> output;
        std::function<void()> onHiddenLine;

        std::function<void(const SymbolLocation &)> onSourceLink;

        void activateSourceLink(std::string_view target) const;
        void updateOutput();
        void clearOutput();
        void copyOutput() const;
    };
}
