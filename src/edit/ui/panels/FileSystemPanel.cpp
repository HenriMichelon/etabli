module etabli.edit.ui.panel.filesystem;

import std;
import etabli.edit.ui.file_tree_view;
import etabli.edit.ui.theme;
import etabli.edit.ui.widgets;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.text_edit;
import etabli.ui.tooltip;

namespace etabli::edit {
    FileSystemPanel::FileSystemPanel(
        const Theme &theme,
        ui::TooltipManager &tooltips)
        : theme{theme},
          tooltips{tooltips} {}

    void FileSystemPanel::eventAttach() {
        Widget::eventAttach();
        const auto bar = Widgets{theme}.addPanelToolbar(*this, true);
        const auto field = bar->create<ui::TextEdit>(ui::Alignment::FILL, std::string{}, true);
        tooltips.add(field, _T("files_filter"), true);
        tree = create<FileTreeView>(ui::Alignment::FILL);
        subscribe(ui::UIEvent::OnTextChange, field->id, [this, field = field.get()](const auto &) {
            tree->setNameFilter(field->getText());
        });
    }

    void FileSystemPanel::setRoot(
        const std::filesystem::path &root,
        std::shared_ptr<const IgnoreRules> rules,
        std::set<std::filesystem::path> expandedDirectories) {
        tree->setRoot(root, std::move(rules), std::move(expandedDirectories));
    }

    std::set<std::filesystem::path> FileSystemPanel::getExpandedDirectories() const {
        return tree->getExpandedDirectories();
    }

    void FileSystemPanel::setIgnorePatterns(std::shared_ptr<const IgnoreRules> rules) {
        tree->setIgnorePatterns(std::move(rules));
    }

    void FileSystemPanel::refreshDirectories(const std::set<std::filesystem::path> &directories) {
        tree->refreshDirectories(directories);
    }

    void FileSystemPanel::refreshLoadedDirectories() { tree->refreshLoadedDirectories(); }

    void FileSystemPanel::setAllExpanded(const bool expanded) { tree->setAllExpanded(expanded); }
}
