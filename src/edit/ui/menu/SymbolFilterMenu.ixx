export module etabli.edit.ui.menu.symbol_filter;

import std;
import etabli.edit.ui.source_tree_view;
import etabli.ui.popup;

export namespace etabli::edit {
    class SymbolFilterMenu : public ui::Popup {
    public:
        SymbolFilterMenu(
            float x,
            float y,
            const std::shared_ptr<SourceTreeView> &view);
        void eventAttach() override;

    private:
        std::weak_ptr<SourceTreeView> view;
    };
}
