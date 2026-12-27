module etabli.edit.ui.settings.panel;
import std;
import etabli.edit.preferences;
import etabli.edit.ui.theme;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.text;
import etabli.ui.modal_dialog;
import etabli.ui.dialog_box;
import etabli.ui.tree_view;
namespace etabli::edit {
    SettingsPanel::SettingsPanel(const std::string &title)
        : ui::ModalDialog{
              title,
              {},
              Theme::SETTINGS_WIDTH,
              Theme::SETTINGS_HEIGHT} {
        setCloseButtonVisible(true);
    }
    void SettingsPanel::onAttach() {
        auto &content = getDialog().getContent();
        categories = content.create<ui::TreeView>(
            "width=" + std::to_string(Theme::SETTINGS_CATEGORIES_WIDTH),
            ui::Alignment::LEFT);
        pages = content.create<ui::Widget>(ui::Alignment::FILL);
        pages->setPadding(Theme::SETTINGS_PADDING);
        pages->skipInvisibleChildren(true);
        addCategories();
        categories->expandAll();
        if (!entries.empty()) {
            categories->select(entries.front().first, true, false);
            entries.front().second->setVisible(true);
        }
        subscribe(ui::UIEvent::OnSelectItem, categories->id, [this](const auto &) {
            const auto selected = categories->getSelectedItem();
            for (const auto &[item, page] : entries) {
                page->setVisible(item == selected);
            }
        });
    }
    void SettingsPanel::addCategory(
        const std::string &label,
        const std::shared_ptr<ui::Widget> &page) {
        const auto item = categories->addItem(std::make_shared<ui::Text>(label));
        page->setVisible(false);
        pages->add(page, ui::Alignment::FILL);
        entries.emplace_back(item, page);
    }
}
