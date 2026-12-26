module etabli.edit.ui.panel.filesystem;

import etabli.edit.ui.widgets;
import etabli.ui.alignment;
import etabli.ui.box;
import etabli.ui.button;
import etabli.ui.event;

namespace etabli::edit {
    FileSystemPanel::FileSystemPanel(const Theme &theme) : theme{theme} {}

    void FileSystemPanel::eventAttach() {
        Widget::eventAttach();
        const auto toolbar = create<ui::Box>(ui::Alignment::TOP);
        toolbar->setSize(0.0f, 27.0f);
        const Widgets widgets{theme};
        const auto expand = widgets.addIconButton(*toolbar, "expand-all.svg", ui::Alignment::LEFT);
        const auto collapse = widgets.addIconButton(*toolbar, "collapse-all.svg", ui::Alignment::LEFT);
        expand->setSize(27.0f, 0.0f);
        collapse->setSize(27.0f, 0.0f);
        tree = create<FileTreeView>(ui::Alignment::FILL);
        subscribe(ui::UIEvent::OnClick, expand->id, [this](const auto &) { tree->setAllExpanded(true); });
        subscribe(ui::UIEvent::OnClick, collapse->id, [this](const auto &) { tree->setAllExpanded(false); });
    }

    void FileSystemPanel::setRoot(
        const std::filesystem::path &root,
        std::shared_ptr<const IgnoreRules> rules) {
        tree->setRoot(root, std::move(rules));
    }

    void FileSystemPanel::setIgnorePatterns(std::shared_ptr<const IgnoreRules> rules) {
        tree->setIgnorePatterns(std::move(rules));
    }

    void FileSystemPanel::refreshDirectories(const std::set<std::filesystem::path> &directories) {
        tree->refreshDirectories(directories);
    }

    void FileSystemPanel::refreshLoadedDirectories() { tree->refreshLoadedDirectories(); }
}
