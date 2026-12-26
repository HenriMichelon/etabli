module etabli.edit.ui.panel.git_file_menu;

import std;
import etabli.context;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.event;
import etabli.ui.menu;

using namespace etabli::ui;

namespace etabli::edit {
    GitFileMenu::GitFileMenu(
        const float x,
        const float y,
        std::function<void(bool)> choose)
        : Popup{
              x,
              y},
          choose{std::move(choose)} {}

    void GitFileMenu::eventAttach() {
        Popup::eventAttach();
        setConsumeMouseEvent(true);
        const auto menu = create<MenuBox>(Alignment::FILL);
        menu->setResources();
        const auto open = menu->addItem(_T("file_treeview_menu_open"));
        const auto ignore = menu->addItem(_T("git_ignore"));
        hangFromAnchor(menu->getContentWidth() + getPadding() * 2, menu->getContentHeight() + getPadding() * 2);
        subscribe(
            UIEvent::OnSelectItem,
            menu->id,
            [callback = choose, open, ignore](const EventMessage<UIEventItem> &event) {
                if (event.payload.index == open || event.payload.index == ignore) {
                    ctx().defer.push([callback, ignore = event.payload.index == ignore] { callback(ignore); });
                }
            });
    }

}
