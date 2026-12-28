module etabli.edit.ui.dialog.search;

import etabli.context;
import etabli.edit.keymap;
import etabli.locale;
import etabli.resources.font;
import etabli.native_window;
import etabli.ui.list_box;
import etabli.edit.ui.widgets;
import etabli.window_event;

using namespace etabli::ui;

namespace etabli::edit {

    SearchDialog::SearchDialog(
        const Theme &theme,
        TooltipManager &tooltipManager,
        const Kind kind,
        const std::string &query,
        SearchProjectPreferences options,
        Search search,
        Remember remember,
        const std::string &directory)
        : ModalDialog{
              kind == Kind::USAGES ? std::vformat(
                                         etabli::_T("search_usages_title"),
                                         std::make_format_args(query))
                                   : etabli::_T("search_dialog_title"),
              {},
              Theme::SEARCH_WIDTH,
              Theme::SEARCH_HEIGHT},
          theme{theme},
          tooltipManager{tooltipManager},
          kind{kind},
          initialQuery{query},
          directory{directory},
          options{std::move(options)},
          search{std::move(search)},
          remember{std::move(remember)} {
        setName("search_dialog");
        setCloseButtonVisible(true);
    }

    void SearchDialog::onAttach() {
        auto &content = getDialog().getContent();
        if (kind != Kind::USAGES) {
            createFilters(content);
        }

        status = content.create<Text>(
            "height=" + std::to_string(Theme::SEARCH_ROW_HEIGHT),
            Alignment::BOTTOM,
            std::string{});
        if (kind != Kind::USAGES) {
            content.skipInvisibleChildren(true);
            textHeader = content.create<Widget>("height=" + std::to_string(Theme::SEARCH_ROW_HEIGHT), Alignment::TOP);
            addTextColumns(*textHeader, etabli::_T("search_column_location"), etabli::_T("search_column_excerpt"));
            textHeader->setVisible(kind == Kind::TEXT);
            symbolHeader = content.create<Widget>("height=" + std::to_string(Theme::SEARCH_ROW_HEIGHT), Alignment::TOP);
            addSymbolColumns(
                *symbolHeader,
                etabli::_T("search_column_name"),
                etabli::_T("search_column_container"),
                etabli::_T("search_column_uri"));
            symbolHeader->setVisible(kind == Kind::SYMBOLS);
        }
        results = content.create<ListBox>(Alignment::FILL);
        results->setName("search_results");
        results->setSelectionMode(SelectionMode::MULTI);
        subscribe(UIEvent::OnSelectItem, results->id, [this](const auto &event) {
            scrollToResult(event.payload.index);
        });
    }

    void SearchDialog::createFilters(Widget &content) {
        tabs = content.create<TabBar>("height=" + std::to_string(Theme::SEARCH_ROW_HEIGHT), Alignment::TOP);
        const Widgets widgets{theme};
        const auto addTab = [&](const char *icon, const char *label) {
            const auto index = tabs->addTab(widgets.createIcon(icon));
            tooltips.push_back(tooltipManager.add(tabs->getTabs()[index].row, _T(label), true));
        };
        addTab("search-text.svg", "search_tab_text");
        addTab("search-symbols.svg", "search_tab_symbols");
        addTab("search-files.svg", "search_tab_files");
        tabs->select(static_cast<etabli::int32>(kind), false);
        subscribe(UIEvent::OnSelectItem, tabs->id, [this](const auto &event) {
            if (event.payload.index < 0 || event.payload.index > static_cast<etabli::int32>(Kind::FILES)) {
                return;
            }
            kind = static_cast<Kind>(event.payload.index);
            textHeader->setVisible(kind == Kind::TEXT);
            symbolHeader->setVisible(kind == Kind::SYMBOLS);
            updateScope();
            query->setFocus();
            refreshResults();
        });

        const auto rowHeight = Theme::SEARCH_ROW_HEIGHT;
        const auto row = content.create<Panel>(Alignment::TOP);
        row->setHeight(rowHeight);
        const auto addTooltip = [this](const std::shared_ptr<Widget> &control, const char *key) {
            tooltips.push_back(tooltipManager.add(control, etabli::_T(key), true));
        };
        const auto historyButton = widgets.addIconButton(*row, "arrow-down.svg", Alignment::LEFTCENTER);
        historyButton->setTabStop(false);
        historyButton->setEnabled(!options.history.empty());
        addTooltip(historyButton, "search_history_hint");
        subscribe(UIEvent::OnClick, historyButton->id, [this, historyButton](const auto &) {
            showHistory(*historyButton);
        });
        const auto addToggle = [&](const char *label, const char *hint, bool SearchProjectPreferences::*option) {
            const auto button = row->create<ToggleButton>(Alignment::RIGHTCENTER);
            button->setSize(rowHeight, rowHeight);
            button->create<Text>(Alignment::CENTER, etabli::_T(label));
            button->setTabStop(false);
            button->setState(options.*option ? CheckWidget::CHECK : CheckWidget::UNCHECK);
            addTooltip(button, hint);
            subscribe(UIEvent::OnStateChange, button->id, [this, button, option](const auto &) {
                options.*option = button->getState() == CheckWidget::CHECK;
                query->setFocus();
                refreshResults();
            });
        };
        addToggle("source_search_word_icon", "source_search_word", &SearchProjectPreferences::wholeWord);
        addToggle("source_search_case_icon", "source_search_case", &SearchProjectPreferences::matchCase);

        query = row->create<TextEdit>(Alignment::FILL, initialQuery, true);
        subscribe(UIEvent::OnTextChange, query->id, [this](const auto &) { refreshResults(); });

        if (!directory.empty()) {
            directoryScope = content.create<Text>(
                "height=" + std::to_string(Theme::SEARCH_ROW_HEIGHT),
                Alignment::TOPLEFT,
                std::vformat(etabli::_T("search_scope_directory"), std::make_format_args(directory)));
        }

        scopeFilters = content.create<Widget>("height=" + std::to_string(Theme::SEARCH_ROW_HEIGHT), Alignment::TOP);
        const auto addFilter = [&](const char *labelKey, bool SearchProjectPreferences::*option) {
            const auto box = scopeFilters->create<CheckBox>(Alignment::LEFTCENTER);
            box->setState(options.*option ? CheckWidget::CHECK : CheckWidget::UNCHECK);
            scopeFilters->create<Text>(Alignment::LEFTCENTER, etabli::_T(labelKey));
            subscribe(UIEvent::OnStateChange, box->id, [this, box, option](const auto &) {
                options.*option = box->getState() == CheckWidget::CHECK;
                refreshResults();
            });
        };
        addFilter("search_scope_project", &SearchProjectPreferences::searchApp);
        addFilter("search_scope_user", &SearchProjectPreferences::searchUser);
        updateScope();
    }

    void SearchDialog::updateScope() {
        const auto scopedText = directoryScope && kind == Kind::TEXT;
        if (directoryScope) {
            directoryScope->setVisible(scopedText);
        }
        scopeFilters->setVisible(!scopedText);
    }

    void SearchDialog::showHistory(const Widget &anchor) {
        dismissHistory();
        historyMenu = std::make_shared<PopupMenu>(
            anchor.getScreenRect(),
            [entries = options.history](MenuBox &menu) {
                for (const auto &entry : entries) {
                    menu.addItem(entry);
                }
            },
            [target = weak_from_this()](const etabli::int32 index) {
                const auto dialog = std::static_pointer_cast<SearchDialog>(target.lock());
                if (!dialog || index < 0 || static_cast<std::size_t>(index) >= dialog->options.history.size()) {
                    return;
                }
                const auto &field = dialog->query;
                field->setText(dialog->options.history[index]);
                field->setFocus();
                field->selectAll();
            });
        getNativeWindow().addUiWindow(historyMenu);
    }

    void SearchDialog::dismissHistory() {
        if (historyMenu && historyMenu->isAttached()) {
            historyMenu->close();
        }
        historyMenu.reset();
    }

    void SearchDialog::selectTab(const Kind tab) const {
        if (tabs && !closing && tab != Kind::USAGES) {
            tabs->select(static_cast<etabli::int32>(tab));
        }
    }

    void SearchDialog::onShow() {
        if (query) {
            query->setFocus();
            query->selectAll();
        } else {
            results->setFocus();
        }
        refreshResults();
    }

    void SearchDialog::onDetach() {
        searchStop.request_stop();
        dismissHistory();
        if (clickTimer) {
            clickTimer->stop();
        }
        for (const auto &tooltip : tooltips) {
            if (tooltip->isAttached()) {
                tooltipManager.remove(tooltip);
            }
        }
        if (remember && query) {
            remember(query->getText(), options);
        }
    }

    bool SearchDialog::onShortcutKey(const Key &key) {
        Key original{};
        switch (Keymap::match(ShortcutContext::SEARCH_DIALOG, key, &original)) {
        case ShortcutCommand::DISMISS:
            closing = true;
            searchStop.request_stop();
            close();
            return true;
        case ShortcutCommand::ENTER:
            activate();
            return true;
        case ShortcutCommand::TAB:
            if (tabs) {
                tabs->select((tabs->getSelected() + 1) % tabs->getCount());
            }
            return true;
        case ShortcutCommand::SEARCH_TEXT:
            selectTab(Kind::TEXT);
            return tabs != nullptr;
        case ShortcutCommand::SEARCH_SYMBOLS:
            selectTab(Kind::SYMBOLS);
            return tabs != nullptr;
        case ShortcutCommand::SEARCH_FILES:
            selectTab(Kind::FILES);
            return tabs != nullptr;
        case ShortcutCommand::UP:
        case ShortcutCommand::DOWN:
        case ShortcutCommand::PAGE_UP:
        case ShortcutCommand::PAGE_DOWN:
            if (results) {
                results->eventKeyDown(original.code);
                return true;
            }
            return false;
        default:
            if (results && getFocusedWidget() == results) {
                return key.code == KeyCode::up || key.code == KeyCode::down || key.code == KeyCode::pageUp ||
                       key.code == KeyCode::pageDown;
            }
            return false;
        }
    }

    void SearchDialog::refreshResults() {
        searchStop.request_stop();
        searchStop = std::stop_source{};
        const auto request = ++generation;
        requestedQuery = query ? query->getText() : initialQuery;
        displayResults({});
        status->setText({});
        if (kind != Kind::USAGES && requestedQuery.empty()) {
            return;
        }
        if (kind == Kind::TEXT) {
            status->setText(_T("search_text_pending"));
        } else if (kind == Kind::USAGES) {
            status->setText(_T("search_usages_pending"));
        }
        search(kind, requestedQuery, options, [target = weak_from_this(), request](const Results &entries) {
            const auto dialog = std::static_pointer_cast<SearchDialog>(target.lock());
            if (!dialog || !dialog->isAttached() || dialog->closing || request != dialog->generation ||
                !dialog->isVisible()) {
                return;
            }
            if (dialog->query && dialog->query->getText() != dialog->requestedQuery) {
                return;
            }
            dialog->displayResults(entries);
        });
    }

    std::shared_ptr<Widget> SearchDialog::addColumn(
        Widget &row,
        const std::string &text,
        const float width) const {
        const auto cell = row.create<Widget>(width > 0.0f ? Alignment::LEFT : Alignment::FILL);
        cell->setWidth(width);
        cell->setDrawBackground(false);
        cell->create<Text>(Alignment::LEFTCENTER, text);
        return cell;
    }

    void SearchDialog::addTextColumns(
        Widget &row,
        const std::string &location,
        const std::string &excerpt) const {
        const auto locationCell = addColumn(row, location, std::max(1.0f, row.getWidth() / 3.0f));
        addColumn(row, excerpt);
        row.subscribe(UIEvent::OnResize, row.id, [&row, locationCell](const auto &) {
            const auto width = std::max(1.0f, row.getWidth() / 3.0f);
            if (locationCell->getRequestedWidth() != width) {
                locationCell->setWidth(width);
            }
        });
    }

    void SearchDialog::addSymbolColumns(
        Widget &row,
        const std::string &name,
        const std::string &container,
        const std::string &uri) const {

        addColumn(row, name, Theme::SEARCH_NAME_WIDTH);
        addColumn(row, container, Theme::SEARCH_CONTAINER_WIDTH);
        addColumn(row, uri);
    }

    void SearchDialog::displayResults(const Results &entries) {
        lastClicked = List::NO_SELECTION;
        if (clickTimer) {
            clickTimer->stop();
        }
        results->removeAllItems();
        const auto lineHeight = status->getFont()->getSize("X", status->getFontScale()).y;
        const auto rowHeight = kind == Kind::USAGES ? 2.0f * lineHeight : lineHeight;
        for (const auto &entry : entries) {
            const auto row = std::make_shared<Widget>();
            row->setDrawBackground(false);
            const auto index = results->addItem(
                row,
                Alignment::LEFT,
                std::format("width={};height={}", results->getWidth(), rowHeight));
            switch (kind) {
            case Kind::FILES:
                row->create<Text>(Alignment::LEFTCENTER, entry.detail);
                break;
            case Kind::SYMBOLS:
                addSymbolColumns(*row, entry.name, entry.container, entry.detail);
                break;
            case Kind::TEXT:
                addTextColumns(*row, entry.name, entry.detail);
                break;
            case Kind::USAGES:
                row->create<Text>(Alignment::TOPLEFT, entry.name);
                row->create<Text>(Alignment::BOTTOMLEFT, entry.detail)->setColorRole("dimmed");
                break;
            }
            row->setUserData(entry.open);
            row->subscribe(UIEvent::OnMouseUp, row->id, [this, index](const auto &event) {
                if (event.payload.button == etabli::MouseButton::left) {
                    clickResult(index);
                }
            });
        }
        if (!entries.empty()) {
            results->select(0);
        }
        const auto count = entries.size();
        status->setText(
            count > 0 ? std::vformat(etabli::_T("search_result_count"), std::make_format_args(count))
                      : etabli::_T("search_no_results"));
    }

    void SearchDialog::clickResult(const etabli::int32 index) {
        if (lastClicked == index && clickTimer && clickTimer->isPending()) {
            activate();
            return;
        }
        if (clickTimer) {
            clickTimer->stop();
        }
        lastClicked = index;
        clickTimer = etabli::ctx().timers.create(Theme::SEARCH_DOUBLE_CLICK_DELAY, [] {});
    }

    void SearchDialog::activate() {
        if (closing) {
            return;
        }
        if (query && query->getText() != requestedQuery) {
            refreshResults();
        }
        if (results->getCount() == 0) {
            return;
        }
        auto selected = results->getSelectedIndices();
        if (selected.empty()) {
            selected.insert(0);
        }
        closing = true;
        searchStop.request_stop();
        for (const auto index : selected) {
            std::any_cast<const std::function<void()> &>(results->getItem(index)->getUserData())();
        }
        close();
    }

    void SearchDialog::scrollToResult(const etabli::int32 index) const {
        const auto item = results->getItem(index);
        if (!item) {
            return;
        }
        const auto &viewport = item->getParent()->getRect();
        const auto &rect = item->getRect();
        const auto scroll = results->getVScrollBar();
        const auto above = rect.y + rect.height - viewport.y - viewport.height;
        const auto below = viewport.y - rect.y;
        if (above > 0) {
            scroll->setValue(scroll->getValue() - above);
        } else if (below > 0) {
            scroll->setValue(scroll->getValue() + below);
        }
    }

}
