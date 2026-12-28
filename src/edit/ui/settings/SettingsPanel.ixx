export module etabli.edit.ui.settings.panel;
import std;
import etabli.ui.core;
import etabli.ui.modal_dialog;
import etabli.ui.tree_view;
import etabli.window_event;
export namespace etabli::edit {
    class SettingsPanel : public ui::ModalDialog {
    public:
        SettingsPanel(const std::string &title);
        void onAttach() override;

    protected:
        std::shared_ptr<ui::TreeView> categories;
        std::shared_ptr<ui::Widget> pages;
        std::vector<std::pair<std::shared_ptr<ui::TreeView::Item>, std::shared_ptr<ui::Widget>>> entries;
        bool onKeyDown(KeyCode key) override;
        virtual void addCategories() = 0;
        std::shared_ptr<ui::TreeView::Item> addCategory(
            const std::string &label,
            const std::shared_ptr<ui::Widget> &page,
            const std::shared_ptr<ui::TreeView::Item> &parent = {});
    };
}
