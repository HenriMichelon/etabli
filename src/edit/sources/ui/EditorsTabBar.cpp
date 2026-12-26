module etabli.edit.sources.editors_tab_bar;

import etabli.context;
import etabli.edit.events;
import etabli.locale;
import etabli.resources.svg;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.confirm_dialog;
import etabli.ui.event;
import etabli.ui.icon_svg;
import etabli.ui.text;
import etabli.window_event;

namespace etabli::edit {
    EditorsTabBar::EditorsTabBar(ui::TooltipManager &tooltips)
        : Widget{WIDGET},
          tooltips{tooltips} {}

    void EditorsTabBar::onAttach() {
        setPadding(0.0f);
        tabBar = create<ui::TabBar>(ui::Alignment::TOP);
        tabBar->setReorderable(true);
        tabBar->setVisible(false);
        content = create<ui::Widget>(ui::Alignment::FILL);
        content->skipInvisibleChildren(true);
        skipInvisibleChildren(true);
        subscribe(ui::UIEvent::OnSelectItem, tabBar->id, [this](const auto &) {
            const auto index = tabBar->getSelected();
            if (index != ui::TabBar::NO_TAB) {
                focusEditor(std::any_cast<const std::filesystem::path &>(tabBar->getTabs()[index].userData));
            }
        });
        subscribe(CLOSE_SOURCE_TAB, id, [this](const auto &event) { requestClose(event.payload); });
    }

    std::shared_ptr<TextEditor> EditorsTabBar::findEditor(const std::filesystem::path &path) const {
        const auto found = editors.find(path);
        return found == editors.end() ? nullptr : found->second.editor;
    }

    void EditorsTabBar::addEditor(
        const std::filesystem::path &path,
        const std::shared_ptr<TextEditor> &editor) {
        const auto label = std::make_shared<ui::Text>(editor->getFileName());
        const auto marker = std::make_shared<ui::Text>("•");
        marker->setVisible(editor->isModified());
        marker->setConsumeMouseEvent(false);
        const auto closeButton = std::make_shared<ui::Button>();
        closeButton->setSize(20.0f, 20.0f);
        static const auto closeSvg = std::make_shared<SVG>(
            R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24"><path d="M6 6l12 12M18 6L6 18" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round"/></svg>)svg",
            SVGBounds::DOCUMENT);
        const auto icon = closeButton->create<ui::IconSVG>(ui::Alignment::FILL, closeSvg);
        icon->setScale(0.8f);
        const auto index = tabBar->addTab(label, "", marker, closeButton);
        tabBar->setUserData(index, path);
        tabBar->setSize(0.0f, tabBar->getContentHeight());
        tabBar->setVisible(true);

        const auto &row = tabBar->getTabs()[index].row;
        const auto requestClose = [target = id, path] { ctx().events.push(CLOSE_SOURCE_TAB, path, target); };
        row->subscribe(ui::UIEvent::OnMouseDown, row->id, [requestClose](const auto &event) {
            if (event.payload.button == MouseButton::middle) {
                requestClose();
            }
        });
        closeButton->subscribe(ui::UIEvent::OnClick, closeButton->id, [requestClose](const auto &) { requestClose(); });

        const auto fullPath = path.u8string();
        editors.emplace(path, EditorTab{editor, tooltips.add(label, {fullPath.begin(), fullPath.end()}, true)});
        editor->setOnTextChange([marker, weak = std::weak_ptr{editor}] {
            if (const auto current = weak.lock()) {
                marker->setVisible(current->isModified());
            }
        });
        editor->setVisible(false);
        content->add(editor, ui::Alignment::FILL);
    }

    int32 EditorsTabBar::findTab(const std::filesystem::path &path) const {
        const auto &tabs = tabBar->getTabs();
        for (auto index = int32{0}; index < tabBar->getCount(); ++index) {
            if (std::any_cast<const std::filesystem::path &>(tabs[index].userData) == path) {
                return index;
            }
        }
        return ui::TabBar::NO_TAB;
    }

    void EditorsTabBar::focusEditor(const std::filesystem::path &path) {
        const auto editor = findEditor(path);
        if (!editor) {
            return;
        }
        std::erase(focusHistory, path);
        focusHistory.push_back(path);
        tabBar->select(findTab(path), false);
        if (activeEditor != editor) {
            if (activeEditor) {
                activeEditor->setVisible(false);
            }
            activeEditor = editor;
            activeEditor->setVisible(true);
        }
        activeEditor->setFocus();
    }

    void EditorsTabBar::requestClose(const std::filesystem::path &path) {
        const auto editor = findEditor(path);
        if (!editor || confirmingClose) {
            return;
        }
        if (!editor->isModified()) {
            closeEditor(path);
            return;
        }
        confirmingClose = true;
        const auto dialog = std::make_shared<ui::ConfirmDialog>(
            editor->getFileName(),
            _T("source_discard_changes"),
            std::vector<std::string>{_T("source_discard"), _T("dialog_cancel")});
        dialog->setOnClose([weak = weak_from_this(), confirmation = std::weak_ptr{dialog}, path](const int32 button) {
            if (const auto current = confirmation.lock()) {
                current->close();
            }
            if (const auto widget = weak.lock()) {
                auto &tabs = static_cast<EditorsTabBar &>(*widget);
                tabs.confirmingClose = false;
                if (button == ui::ConfirmDialog::BUTTON_CONFIRM) {
                    tabs.closeEditor(path);
                }
            }
        });
        dialog->add(*this);
        dialog->show();
    }

    void EditorsTabBar::closeEditor(const std::filesystem::path &path) {
        const auto found = editors.find(path);
        if (found == editors.end()) {
            return;
        }
        const auto index = findTab(path);
        const auto editor = found->second.editor;
        const auto wasActive = activeEditor == editor;
        if (wasActive) {
            editor->setVisible(false);
            activeEditor.reset();
            tabBar->select(ui::TabBar::NO_TAB, false);
        }
        editor->setOnTextChange({});
        content->remove(editor);
        tooltips.remove(found->second.tooltip);
        editors.erase(found);
        std::erase(focusHistory, path);
        tabBar->removeTab(index);
        tabBar->setSize(0.0f, tabBar->getContentHeight());
        if (editors.empty()) {
            tabBar->setVisible(false);
        } else if (wasActive) {
            if (!focusHistory.empty()) {
                const auto next = focusHistory.back();
                focusEditor(next);
            } else {
                const auto next = std::min(index, tabBar->getCount() - 1);
                focusEditor(std::any_cast<const std::filesystem::path &>(tabBar->getTabs()[next].userData));
            }
        }
    }
}
