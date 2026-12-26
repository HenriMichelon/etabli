module etabli.edit.sources.search_bar;

import etabli.context;
import etabli.edit.events;
import etabli.locale;
import etabli.native_window;
import etabli.resources.svg;
import etabli.ui.alignment;
import etabli.ui.check_widget;
import etabli.ui.event;
import etabli.ui.icon_svg;
import etabli.utils;

namespace etabli::edit {
    using namespace ui;

    namespace {
        constexpr float ROW_HEIGHT{34.0f};
    }

    SearchBar::SearchBar(TextEditor &editor,
                         TooltipManager &tooltips)
        : editor{editor},
          tooltips{tooltips} {
        setVisible(false);
    }

    void SearchBar::onAttach() {
        setPadding(0.0f);
        setHeight(ROW_HEIGHT);
        skipInvisibleChildren(true);
        const auto searchRow = create<Panel>(Alignment::TOP);
        searchRow->setHeight(ROW_HEIGHT);
        replaceRow = create<Panel>(Alignment::TOP);
        replaceRow->setHeight(ROW_HEIGHT);
        replaceRow->setVisible(false);

        const auto iconControl = [this](Widget &control, const std::string_view path, const std::string &hint) {
            auto svg = std::format(
                R"svg(<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 24 24"><path d="{}" fill="none" stroke="currentColor" stroke-width="1.7" stroke-linecap="round" stroke-linejoin="round"/></svg>)svg",
                path);
            const auto icon = control.create<IconSVG>(Alignment::FILL, std::make_shared<SVG>(svg));
            icon->setScale(0.66f);
            control.setSize(26.0f, 26.0f);
            control.setTabStop(false);
            hints.push_back(tooltips.add(control.shared_from_this(), _T(hint), true));
            subscribe(UIEvent::OnKeyDown, control.id, [this](const auto &event) { handleKey(event.payload.key); });
        };
        const auto addButton = [this, &iconControl](Widget &row,
                                                    Alignment alignment,
                                                    std::string_view path,
                                                    const std::string &hint,
                                                    std::function<void()> action) {
            const auto control = row.create<Button>(alignment);
            iconControl(*control, path, hint);
            subscribe(UIEvent::OnClick, control->id, [action = std::move(action)](const auto &) { action(); });
            return control;
        };
        const auto addToggle =
            [&iconControl](Widget &row, Alignment alignment, std::string_view path, const std::string &hint) {
                const auto control = row.create<ToggleButton>(alignment);
                iconControl(*control, path, hint);
                return control;
            };
        expand = addToggle(*searchRow, Alignment::LEFTCENTER, "M9 5l7 7-7 7", "source_search_replace");
        addButton(*searchRow, Alignment::RIGHTCENTER, "M6 6l12 12M18 6L6 18", "source_search_close", [this] {
            close();
        });
        next = addButton(*searchRow, Alignment::RIGHTCENTER, "M12 5v14m-5-5 5 5 5-5", "source_search_next", [this] {
            navigate(true);
        });
        previous = addButton(*searchRow,
                             Alignment::RIGHTCENTER,
                             "M12 19V5m-5 5 5-5 5 5",
                             "source_search_previous",
                             [this] { navigate(false); });
        result = searchRow->create<Text>(Alignment::RIGHTCENTER, _T("source_search_no_results"));
        regex = addToggle(*searchRow,
                          Alignment::RIGHTCENTER,
                          "M15 5v12M10 8l10 6M10 14l10-6M5 17h.1",
                          "source_search_regex");
        wholeWord = addToggle(*searchRow,
                              Alignment::RIGHTCENTER,
                              "M4 5v14m16-14v14M7 9l2 6 3-5 3 5 2-6",
                              "source_search_word");
        matchCase = addToggle(*searchRow,
                              Alignment::RIGHTCENTER,
                              "M4 17l4-10 4 10M6 13h4m9-2c-7-2-7 9 0 6v-6",
                              "source_search_case");
        query = searchRow->create<TextEdit>(Alignment::FILL);
        hints.push_back(tooltips.add(query, _T("source_search_find"), true));

        replaceAll = addButton(*replaceRow,
                               Alignment::RIGHTCENTER,
                               "M5 8h14l-3-3m3 3-3 3M19 16H5l3-3m-3 3 3 3",
                               "source_search_replace_all",
                               [this] { replace(true); });
        replaceOne = addButton(*replaceRow,
                               Alignment::RIGHTCENTER,
                               "M4 7h15l-4-4m4 4-4 4M5 17h14",
                               "source_search_replace",
                               [this] { replace(false); });
        replacement = replaceRow->create<TextEdit>(Alignment::FILL);
        hints.push_back(tooltips.add(replacement, _T("source_search_replace"), true));

        subscribe(UIEvent::OnStateChange, expand->id, [this](const auto &) {
            setReplacing(expand->getState() == CheckWidget::CHECK);
        });
        const auto queryChanged = [this](const auto &) {
            if (active) {
                refreshMatches();
                if (current) {
                    select(*current);
                }
            }
        };
        subscribe(UIEvent::OnTextChange, query->id, queryChanged);
        for (const auto &option : {matchCase, wholeWord, regex}) {
            subscribe(UIEvent::OnStateChange, option->id, queryChanged);
        }
        subscribe(UIEvent::OnKeyDown, query->id, [this](const auto &event) { handleKey(event.payload.key); });
        subscribe(UIEvent::OnKeyDown, replacement->id, [this](const auto &event) {
            handleKey(event.payload.key, true);
        });
    }

    void SearchBar::setReplacing(const bool replacing) {
        replaceRow->setVisible(replacing);
        setHeight(ROW_HEIGHT * (replacing ? 2.0f : 1.0f));
        if (!replacing && replacement->isFocused()) {
            query->setFocus();
        }
    }

    void SearchBar::open(const bool replacing) {
        if (!active) {
            active = true;
            setVisible(true);
            const auto selection = editor.getSelectedText();
            if (!selection.empty() && !selection.contains('\n')) {
                query->setText(selection);
            }
            refreshMatches();
            if (current) {
                select(*current);
            }
        }
        if (replacing) {
            expand->setState(CheckWidget::CHECK);
            setReplacing(true);
        }
        const auto field = replacing && !query->getText().empty() ? replacement : query;
        field->setFocus();
        field->selectAll();
    }

    void SearchBar::close() {
        active = false;
        setVisible(false);
        editor.setSearchRanges({});
        editor.setFocus();
    }

    void SearchBar::removeTooltips() {
        for (const auto &hint : hints) {
            tooltips.remove(hint);
        }
        hints.clear();
    }

    void SearchBar::documentChanged() {
        if (active) {
            refreshMatches();
        }
    }

    bool SearchBar::handleKey(const KeyCode key,
                              const bool replacing) {
        if (!active) {
            return false;
        }
        const auto modifiers = getNativeWindow().getInputModifiers();
        if (key == KeyCode::escape && !modifiers.shift) {
            close();
            return true;
        }
        constexpr auto keyF = static_cast<KeyCode>(33);
        constexpr auto keyH = static_cast<KeyCode>(35);
        constexpr auto keyS = static_cast<KeyCode>(31);
        constexpr auto keyW = static_cast<KeyCode>(17);
        if (modifiers.ctrl && !modifiers.alt && !modifiers.shift && !modifiers.super) {
            if (key == keyF || key == keyH) {
                open(key == keyH);
                return true;
            }
            if (key == keyS || key == keyW) {
                ctx().events.pushFrom(getNativeWindow().id, key == keyS ? SAVE_SOURCE : CLOSE_ACTIVE_SOURCE);
                return true;
            }
        }
        if (key == KeyCode::enter || key == KeyCode::keypadEnter) {
            if (replacing) {
                replace(false);
            } else {
                navigate(!modifiers.shift);
            }
            return true;
        }
        return false;
    }

    void SearchBar::refreshMatches(const bool forReplacement) {
        matches.clear();
        current.reset();
        invalidPattern = false;
        const auto needle = query->getText();
        std::vector<TextEditor::SearchRange> ranges;
        if (!needle.empty()) {
            const auto text = editor.getText();
            std::vector<std::size_t> lineStarts;
            std::size_t lineStart = 0;
            for (const auto &line : editor.getLines()) {
                lineStarts.push_back(lineStart);
                lineStart += line.size() + 1;
            }
            const auto positionAt = [&](const std::size_t offset) {
                const auto line = std::ranges::upper_bound(lineStarts, offset) - lineStarts.begin() - 1;
                return TextEditor::Position{static_cast<std::size_t>(line), offset - lineStarts[line]};
            };
            const auto wordByte = [](const unsigned char c) { return std::isalnum(c) || c == '_' || c >= 0x80; };
            const auto beginsCharacter = [&](const std::size_t offset) {
                return offset == text.size() || (static_cast<unsigned char>(text[offset]) & 0xC0) != 0x80;
            };
            const auto caseSensitive = matchCase->getState() == CheckWidget::CHECK;
            const auto wordsOnly = wholeWord->getState() == CheckWidget::CHECK;
            const auto value = forReplacement ? replacement->getText() : std::string{};
            const auto accepts = [&](const std::size_t from, const std::size_t to) {
                if (!beginsCharacter(from) || !beginsCharacter(to)) {
                    return false;
                }
                return !wordsOnly ||
                       ((from == 0 || !wordByte(text[from - 1])) && (to == text.size() || !wordByte(text[to])));
            };
            const auto addMatch = [&](const std::size_t from, const std::size_t to, std::string value) {
                const TextEditor::SearchRange range{positionAt(from), positionAt(to)};
                ranges.push_back(range);
                matches.push_back({from, to - from, range, std::move(value)});
            };
            if (regex->getState() == CheckWidget::CHECK) {
                try {
                    auto flags = std::regex_constants::ECMAScript;
                    flags |= std::regex_constants::multiline;
                    if (!caseSensitive) {
                        flags |= std::regex_constants::icase;
                    }
                    const std::regex expression{needle, flags};
                    for (auto it = std::sregex_iterator{text.begin(), text.end(), expression};
                         it != std::sregex_iterator{};
                         ++it) {
                        const auto from = static_cast<std::size_t>(it->position());
                        const auto to = from + static_cast<std::size_t>(it->length());
                        if (accepts(from, to)) {
                            addMatch(from, to, forReplacement ? it->format(value) : std::string{});
                        }
                    }
                } catch (const std::regex_error &) {
                    ranges.clear();
                    matches.clear();
                    invalidPattern = true;
                }
            } else {
                const auto haystack = caseSensitive ? text : to_lower(text);
                const auto term = caseSensitive ? needle : to_lower(needle);
                std::size_t offset = 0;
                for (auto from = haystack.find(term, offset); from != std::string::npos;
                     from = haystack.find(term, offset)) {
                    const auto to = from + term.size();
                    offset = from + 1;
                    if (accepts(from, to)) {
                        addMatch(from, to, value);
                        offset = to;
                    }
                }
            }
        }
        if (!matches.empty()) {
            const auto anchor = editor.getSelectionStart();
            const auto found = std::lower_bound(
                matches.begin(),
                matches.end(),
                anchor,
                [](const Match &match, const TextEditor::Position &position) { return match.range.first < position; });
            current = found == matches.end() ? 0 : static_cast<std::size_t>(found - matches.begin());
        }
        editor.setSearchRanges(std::move(ranges));
        updateControls();
    }

    void SearchBar::updateControls() const {
        const auto count = matches.size();
        const auto index = current.value_or(0) + 1;
        result->setText(invalidPattern ? _T("source_search_invalid_regex")
                        : count == 0 ? _T("source_search_no_results")
                                     : std::vformat(_T("source_search_results"), std::make_format_args(index, count)));
        previous->setEnabled(count > 0);
        next->setEnabled(count > 0);
        const auto canReplace = count > 0 && !editor.isReadOnly();
        replaceOne->setEnabled(canReplace);
        replaceAll->setEnabled(canReplace);
    }

    void SearchBar::select(const std::size_t index) {
        current = index;
        const auto &[start, end] = matches[index].range;
        editor.setCaret(start, false, false);
        editor.setCaret(end, true, false);
        updateControls();
    }

    void SearchBar::navigate(const bool forward) {
        refreshMatches();
        if (!current) {
            return;
        }
        const auto index = *current;
        const auto &range = matches[index].range;
        const auto selected = editor.getSelectionStart() == range.first && editor.getSelectionEnd() == range.second;
        if (selected || !forward) {
            select(forward ? (index + 1) % matches.size() : (index == 0 ? matches.size() - 1 : index - 1));
        } else {
            select(index);
        }
    }

    void SearchBar::replace(const bool all) {
        if (editor.isReadOnly()) {
            return;
        }
        refreshMatches(true);
        if (!current) {
            return;
        }
        const auto text = editor.getText();
        const auto first = all ? std::size_t{0} : *current;
        const auto last = all ? matches.size() : *current + 1;
        auto after = matches[first].range.first;
        if (!all) {
            for (const auto c : matches[first].replacement) {
                if (c == '\n') {
                    ++after.line;
                    after.column = 0;
                } else {
                    ++after.column;
                }
            }
        }
        std::string updated;
        updated.reserve(text.size());
        std::size_t offset = 0;
        for (auto index = first; index < last; ++index) {
            const auto &match = matches[index];
            updated.append(text, offset, match.offset - offset);
            updated += match.replacement;
            offset = match.offset + match.length;
        }
        updated.append(text, offset);
        if (updated != text) {
            editor.replaceText(updated);
        }
        if (!all) {
            editor.setCaret(after, false, false);
            refreshMatches();
            if (current) {
                select(*current);
            }
        }
    }

}
