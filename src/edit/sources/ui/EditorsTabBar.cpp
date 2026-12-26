module etabli.edit.sources.editors_tab_bar;

import etabli.context;
import etabli.edit.events;
import etabli.edit.sources.text_position;
import etabli.locale;
import etabli.native_window;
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
        saveButton = tabBar->create<ui::Button>(ui::Alignment::RIGHTCENTER);
        saveButton->setSize(25.0f, 25.0f);
        saveButton->setEnabled(false);
        const auto saveSvg = std::make_shared<SVG>(
            R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24"><path d="M4 3h13l3 3v15H4zM8 3v6h8V3M8 21v-8h8v8" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linejoin="round"/></svg>)svg");
        saveButton->create<ui::IconSVG>(ui::Alignment::FILL, saveSvg)->setScale(0.7f);
        tooltips.add(saveButton, _T("source_save"), true);
        subscribe(ui::UIEvent::OnClick, saveButton->id, [this](const auto &) { saveActive(); });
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

    std::shared_ptr<SourceEditor> EditorsTabBar::findEditor(const std::filesystem::path &path) const {
        const auto found = editors.find(path);
        return found == editors.end() ? nullptr : found->second.source;
    }

    void EditorsTabBar::addEditor(const std::filesystem::path &path,
                                  const std::shared_ptr<SourceEditor> &source) {
        const auto &editor = source->getTextEditor();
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
        editors.emplace(
            path,
            EditorTab{source, marker, tooltips.add(label, std::string{fullPath.begin(), fullPath.end()}, true)});
        editor->setOnTextChange([this, path, weak = std::weak_ptr{source}, marker] {
            if (const auto current = weak.lock()) {
                current->documentChanged();
                const auto modified = current->getTextEditor()->isModified();
                marker->setVisible(modified);
                if (activePath == path) {
                    saveButton->setEnabled(modified);
                }
            }
        });
        editor->setOnCaretMove([this, path] {
            if (activePath == path) {
                publishPosition();
            }
        });
        source->setVisible(false);
        content->add(source, ui::Alignment::FILL);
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
        const auto source = findEditor(path);
        if (!source) {
            return;
        }
        std::erase(focusHistory, path);
        focusHistory.push_back(path);
        tabBar->select(findTab(path), false);
        if (activePath != path) {
            if (activePath) {
                findEditor(*activePath)->setVisible(false);
            }
            activePath = path;
            source->setVisible(true);
        }
        const auto &editor = source->getTextEditor();
        editor->setFocus();
        saveButton->setEnabled(editor->isModified());
        publishPosition();
    }

    void EditorsTabBar::publishPosition() const {
        std::optional<TextPosition> position;
        if (activePath) {
            const auto &editor = findEditor(*activePath)->getTextEditor();
            position = TextPosition{editor->getCaret().line, editor->getCaretDisplayColumn()};
        }
        ctx().events.pushFrom(getNativeWindow().id, SOURCE_CARET_MOVED, position);
    }

    bool EditorsTabBar::save(const std::filesystem::path &path) {
        const auto found = editors.find(path);
        if (found == editors.end() || !found->second.source->save()) {
            return false;
        }
        found->second.modified->setVisible(false);
        if (activePath == path) {
            saveButton->setEnabled(false);
        }
        return true;
    }

    void EditorsTabBar::saveActive() {
        if (activePath && !confirmingClose) {
            save(*activePath);
        }
    }

    void EditorsTabBar::findActive(const bool replace) {
        if (activePath && !confirmingClose) {
            findEditor(*activePath)->find(replace);
        }
    }

    void EditorsTabBar::closeActive() {
        if (activePath) {
            const auto path = *activePath;
            requestClose(path);
        }
    }

    void EditorsTabBar::requestClose(const std::filesystem::path &path) {
        const auto source = findEditor(path);
        if (!source || confirmingClose) {
            return;
        }
        const auto &editor = source->getTextEditor();
        if (!editor->isModified()) {
            closeEditor(path);
            return;
        }
        confirmingClose = true;
        const auto dialog = std::make_shared<ui::ConfirmDialog>(
            editor->getFileName(),
            _T("source_discard_changes"),
            std::vector<std::string>{_T("source_save"), _T("source_discard"), _T("dialog_cancel")});
        dialog->setOnClose([weak = weak_from_this(), confirmation = std::weak_ptr{dialog}, path](const int32 button) {
            if (const auto current = confirmation.lock()) {
                current->close();
            }
            if (const auto widget = weak.lock()) {
                auto &tabs = static_cast<EditorsTabBar &>(*widget);
                tabs.confirmingClose = false;
                constexpr auto discardButton = 1;
                if (button == discardButton || (button == ui::ConfirmDialog::BUTTON_CONFIRM && tabs.save(path))) {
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
        const auto &source = found->second.source;
        const auto wasActive = activePath == path;
        if (wasActive) {
            source->setVisible(false);
            activePath.reset();
            tabBar->select(ui::TabBar::NO_TAB, false);
        }
        source->getTextEditor()->setOnTextChange({});
        source->getTextEditor()->setOnCaretMove({});
        source->removeTooltips();
        content->remove(source);
        tooltips.remove(found->second.tooltip);
        editors.erase(found);
        std::erase(focusHistory, path);
        tabBar->removeTab(index);
        tabBar->setSize(0.0f, tabBar->getContentHeight());
        if (editors.empty()) {
            tabBar->setVisible(false);
            saveButton->setEnabled(false);
            publishPosition();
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
