export module etabli.edit.ui.menu.symbol_sort;

import std;
import etabli.edit.ui.source_tree_view;
import etabli.ui.popup;

export namespace etabli::edit {
    class SymbolSortMenu : public ui::Popup {
    public:
        SymbolSortMenu(
            float x,
            float y,
            const std::shared_ptr<SourceTreeView> &view);
        void eventAttach() override;

    private:
        std::weak_ptr<SourceTreeView> view;
    };
}
