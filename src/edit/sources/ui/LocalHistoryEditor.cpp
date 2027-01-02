/*
 * GNU LGPL v3 with AI Restrictions
 * Copyright (c) 2026-present, Henri Michelon
 *
 * This software is licensed under the GNU Lesser General Public
 * License version 3 (LGPL v3), with additional restrictions
 * prohibiting its use for training or improving artificial
 * intelligence and machine learning systems.
 *
 * Commercial use, modification, and redistribution are permitted,
 * subject to the terms and conditions of the license.
 *
 * This software is provided "AS IS", without warranty of any kind.
 *
 * See the LICENSE file at the root of this repository for
 * the complete license terms and conditions.
 */

module etabli.edit.sources.local_history_editor;

import std;
import etabli.edit.local_history;
import etabli.edit.sources.source_editor_widget;
import etabli.edit.ui.theme;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.text;
import etabli.ui.tree_view;

namespace etabli::edit {
    namespace {
        std::string displayPath(const std::filesystem::path &path) {
            const auto value = path.generic_u8string();
            return {value.begin(), value.end()};
        }

        std::string actionLabel(const LocalHistoryAction action) {
            switch (action) {
            case LocalHistoryAction::CREATED:
                return _T("local_history_created");
            case LocalHistoryAction::MODIFIED:
                return _T("local_history_modified");
            case LocalHistoryAction::REMOVED:
                return _T("local_history_removed");
            case LocalHistoryAction::RENAMED:
                return _T("local_history_renamed");
            case LocalHistoryAction::RESTORED:
                return _T("local_history_restored");
            }
            return {};
        }
    }

    LocalHistoryEditor::LocalHistoryEditor(
        const std::filesystem::path &root,
        const std::filesystem::path &path,
        Restore restore)
        : Widget{WIDGET},
          root{root},
          path{path},
          restore{std::move(restore)} {
        std::error_code error;
        directory = std::filesystem::is_directory(std::filesystem::symlink_status(path, error));
    }

    void LocalHistoryEditor::onAttach() {
        restoreButton = create<ui::Button>(
            "height=" + std::to_string(Theme::SETTINGS_FIELD_HEIGHT),
            ui::Alignment::BOTTOM);
        restoreButton->create<ui::Text>(ui::Alignment::CENTER, _T("local_history_restore"));
        tree = create<ui::TreeView>(ui::Alignment::TOP);
        preview = create<TextEditor>(ui::Alignment::FILL);
        preview->setReadOnly(true);

        subscribe(ui::UIEvent::OnSelectItem, tree->id, [this](const auto &event) {
            const auto item = std::dynamic_pointer_cast<ui::TreeView::Item>(event.payload.item);
            const auto version = item ? std::any_cast<LocalHistorySelection>(&item->getUserData()) : nullptr;
            selectVersion(version ? *version : LocalHistorySelection{});
        });
        subscribe(ui::UIEvent::OnClick, restoreButton->id, [this](const auto &) {
            if (!selection.snapshot.empty()) {
                restore(selection.target, selection.snapshot);
            }
        });
        onResize();
        refresh();
    }

    void LocalHistoryEditor::onResize() {
        const auto height = getHeight() / 3.0f;
        if (tree && tree->getRequestedHeight() != height) {
            tree->setHeight(height);
        }
    }

    void LocalHistoryEditor::refresh() {
        const auto entries = LocalHistory::read(root, path, directory);
        tree->updateItems([&] {
            tree->removeAllItems();
            if (entries.empty()) {
                tree->addItem(std::make_shared<ui::Text>(_T("local_history_empty")));
            }
            for (const auto &entry : entries) {
                const auto date = std::format("{:%F %T} UTC", std::chrono::floor<std::chrono::seconds>(entry.time));
                const auto name = displayPath(entry.path);
                const auto title = entry.previousPath.empty() ? name : displayPath(entry.previousPath) + " → " + name;
                const auto label = date + " · " + actionLabel(entry.action) + " · " + title;
                const auto item = tree->addItem(std::make_shared<ui::Text>(label));
                const auto target = root / entry.path;
                if (!entry.snapshot.empty()) {
                    item->setUserData(LocalHistorySelection{target, entry.snapshot});
                }
                if (!entry.previousSnapshot.empty()) {
                    tree->addItem(item, std::make_shared<ui::Text>(_T("local_history_before")))
                        ->setUserData(LocalHistorySelection{target, entry.previousSnapshot});
                    tree->expand(item);
                }
            }
        });
        selectVersion({});
    }

    void LocalHistoryEditor::selectVersion(const LocalHistorySelection &version) {
        selection = version;
        restoreButton->setEnabled(!selection.snapshot.empty());
        if (selection.snapshot.empty()) {
            preview->clear();
            return;
        }
        std::ifstream input{selection.snapshot, std::ios::binary};
        const std::string bytes{std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
        if (!input || input.bad() || bytes.contains('\0')) {
            preview->setText(_T("local_history_unavailable"));
        } else {
            preview->setText(bytes);
        }
    }
}
