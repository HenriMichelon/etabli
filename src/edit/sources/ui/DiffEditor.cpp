module etabli.edit.sources.diff_editor;

import std;
import etabli.context;
import etabli.edit.events;
import etabli.edit.sources.editor_font;
import etabli.edit.sources.lsp_types;
import etabli.edit.ui.theme;
import etabli.event_manager;
import etabli.locale;
import etabli.native_window;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.text;
import etabli.ui.tree_view;

namespace etabli::edit {
    DiffEditor::DiffEditor(
        const std::filesystem::path &file,
        const Theme &theme)
        : Widget{WIDGET},
          theme{theme} {
        allowFocus = true;
        lines = create<ui::TreeView>(ui::Alignment::FILL);
        lines->setFont(loadEditorFont());
        lines->setFontScale(getSourceEditorFontScale());
        subscribe(ui::UIEvent::OnDoubleClickItem, lines->id, [this, file](const auto &event) {
            if (!event.payload.item) {
                return;
            }
            const auto target = std::any_cast<std::size_t>(&event.payload.item->getUserData());
            std::error_code error;
            if (target && *target && std::filesystem::is_regular_file(file, error)) {
                ctx().events.pushFrom(getNativeWindow().id, NAVIGATE_SOURCE, SymbolLocation{file, *target - 1});
            }
        });
    }

    void DiffEditor::setDiff(const std::string &diff) {
        lines->updateItems([&] {
            lines->removeAllItems();
            std::istringstream input{diff.empty() ? _T("git_empty_diff") : diff};
            std::size_t sourceLine = 0;
            for (std::string line; std::getline(input, line);) {
                std::size_t target = 0;
                if (line.starts_with("@@ ")) {
                    sourceLine = 0;
                    const auto range = line.find(" +");
                    if (range != std::string::npos) {
                        const auto end = line.data() + line.size();
                        const auto [next, error] = std::from_chars(line.data() + range + 2, end, sourceLine);
                        if (error == std::errc{}) {
                            if (std::string_view(next, end).starts_with(",0 ")) {
                                ++sourceLine;
                            }
                            target = sourceLine;
                        }
                    }
                } else if (line.starts_with("diff ")) {
                    sourceLine = 0;
                } else if (sourceLine && !line.empty()) {
                    if (line.front() == ' ' || line.front() == '+') {
                        target = sourceLine++;
                    } else if (line.front() == '-') {
                        target = sourceLine;
                    }
                }
                const auto label = std::make_shared<ui::Text>(line.empty() ? " " : line);
                if (line.starts_with("@@ ")) {
                    label->setTextColor(theme.GIT_PANEL_COLORS.modified);
                } else if (line.starts_with("+")) {
                    label->setTextColor(theme.GIT_PANEL_COLORS.added);
                } else if (line.starts_with("-")) {
                    label->setTextColor(theme.GIT_PANEL_COLORS.deleted);
                }
                lines->addItem(label)->setUserData(target);
            }
        });
    }
}
