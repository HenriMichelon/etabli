export module etabli.edit.context;

import std;
import etabli.edit.keymap;
import etabli.edit.sources.lsp_servers;
import etabli.native_window;
import etabli.ui.tooltip;

export namespace etabli::edit {
    struct Context {
        NativeWindow &window;
        ui::TooltipManager tooltipManager;
        KeymapManager keymap;
        LanguageServers languageServers;

        Context(NativeWindow &window,
                std::function<void()> requestQuit)
            : window{window},
              tooltipManager{window},
              keymap{window,
                     std::move(requestQuit)} {}
    };
}
