module etabli.app.keymap_window;

import std;
import etabli.app.keymap;
import etabli.app.theme;
import etabli.geometry_2d;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.drop_down_list;
import etabli.ui.event;
import etabli.ui.floating_window;
import etabli.ui.key_chord;
import etabli.ui.panel;
import etabli.ui.text;
import etabli.utils;
import etabli.window_event;

namespace etabli {
    namespace {
        constexpr std::array groups{
            std::pair{ShortcutContext::DESKTOP, "etabli_keymap_desktop"},
            std::pair{ShortcutContext::APPLICATIONS, "etabli_applications"},
            std::pair{ShortcutContext::FILES, "etabli_keymap_files"},
            std::pair{ShortcutContext::FILE_SELECTION, "etabli_keymap_selection"},
        };
    }

    KeymapWindow::KeymapWindow(
        Rect workspace,
        Rect rect,
        std::string selection,
        const theme::Theme &appearance)
        : ui::FloatingWindow{
              ui::FloatingWindowConfiguration{
                  .title = _T("etabli_keymap"),
                  .initialRect = rect,
                  .workspace = workspace,
                  .minimumWidth = appearance.getLayout().categoryMinimumSize.width,
                  .minimumHeight = appearance.getKeymapMinimumHeight()},
              appearance.createWorkbenchWindowStyle(getResourceDirectory() / "icons")},
          appearance{appearance},
          restoredSelection{std::move(selection)} {}

    void KeymapWindow::onAttach() {
        ui::FloatingWindow::onAttach();
        auto &content = getContent();
        const auto field = "height=" + std::to_string(appearance.getSettingsFieldHeight());
        std::vector<std::string> labels;
        for (const auto &group : groups) {
            labels.push_back(_T(group.second));
        }

        const auto entries = Keymap::instance().getEntries();
        const auto restored = std::ranges::find_if(entries, [this](const auto &entry) {
            return entry.id == restoredSelection;
        });
        auto group = groups.begin();
        if (restored != entries.end()) {
            group = std::ranges::find_if(groups, [restored](const auto &item) {
                return item.first == restored->context;
            });
        }
        content.create<ui::Text>(ui::Alignment::TOP, _T("etabli_keymap_context"));
        contexts = content.create<ui::DropDownList>(
            field,
            ui::Alignment::TOP,
            labels,
            static_cast<int>(group - groups.begin()));
        content.create<ui::Text>(ui::Alignment::TOP, _T("etabli_keymap_command"));
        bindings = content.create<ui::DropDownList>(field, ui::Alignment::TOP);
        current = content.create<ui::Text>(ui::Alignment::TOP);
        const auto record = content.create<ui::Button>(field, ui::Alignment::TOP);
        record->create<ui::Text>(ui::Alignment::CENTER, _T("etabli_keymap_record"));
        const auto clear = content.create<ui::Button>(field, ui::Alignment::TOP);
        clear->create<ui::Text>(ui::Alignment::CENTER, _T("etabli_keymap_clear"));
        const auto reset = content.create<ui::Button>(field, ui::Alignment::TOP);
        reset->create<ui::Text>(ui::Alignment::CENTER, _T("etabli_keymap_reset"));
        status = content.create<ui::Text>(ui::Alignment::TOP);

        showBindings();
        restoredSelection.clear();
        subscribe(ui::UIEvent::OnSelectItem, contexts->id, [this](const auto &) { showBindings(); });
        subscribe(ui::UIEvent::OnSelectItem, bindings->id, [this](const auto &) { showCurrent(); });
        const auto connect = [this](const ui::Button &button, auto action) {
            subscribe(ui::UIEvent::OnClick, button.id, [action](const auto &) { action(); });
            subscribe(ui::UIEvent::OnKeyDown, button.id, [action](const auto &event) {
                if (event.payload.key == KeyCode::enter || event.payload.key == KeyCode::keypadEnter) {
                    action();
                }
            });
        };
        connect(*record, [this] {
            if (captureIndex) {
                showCurrent();
            } else if ((captureIndex = selectedBinding())) {
                status->setText(_T("etabli_keymap_capture"));
            }
        });
        connect(*clear, [this] {
            if (const auto index = selectedBinding()) {
                const auto result = Keymap::instance().setChord(*index, {});
                showCurrent();
                if (result == ShortcutUpdate::SAVE_FAILED) {
                    status->setText(_T("etabli_keymap_save_failed"));
                }
            }
        });
        connect(*reset, [this] {
            const auto saved = Keymap::instance().reset();
            showCurrent();
            if (!saved) {
                status->setText(_T("etabli_keymap_save_failed"));
            }
        });
    }

    void KeymapWindow::onLostFocus() {
        ui::FloatingWindow::onLostFocus();
        captureIndex.reset();
        if (status) {
            status->setText({});
        }
    }

    void KeymapWindow::showBindings() {
        visibleBindings.clear();
        std::vector<std::string> labels;
        std::string selected;
        const auto group = contexts->getSelectedIndex();
        if (group >= 0 && static_cast<std::size_t>(group) < groups.size()) {
            const auto entries = Keymap::instance().getEntries();
            for (std::size_t index = 0; index < entries.size(); ++index) {
                const auto &entry = entries[index];
                if (entry.context == groups[group].first) {
                    visibleBindings.push_back(index);
                    labels.push_back(std::format("{} ({})", _T(entry.label), entry.defaultChord.shortcut()));
                    if (entry.id == restoredSelection) {
                        selected = labels.back();
                    }
                }
            }
        }
        if (selected.empty() && !labels.empty()) {
            selected = labels.front();
        }
        bindings->setItems(labels, selected);
        showCurrent();
    }

    std::optional<std::size_t> KeymapWindow::selectedBinding() const {
        const auto index = bindings->getSelectedIndex();
        if (index >= 0 && static_cast<std::size_t>(index) < visibleBindings.size()) {
            return visibleBindings[index];
        }
        return {};
    }

    std::string KeymapWindow::getSelection() const {
        if (const auto index = selectedBinding()) {
            return Keymap::instance().getEntries()[*index].id;
        }
        return {};
    }

    void KeymapWindow::showCurrent() {
        captureIndex.reset();
        status->setText({});
        if (const auto index = selectedBinding()) {
            const auto &chord = Keymap::instance().getEntries()[*index].chord;
            current->setText(chord ? chord->shortcut() : _T("etabli_keymap_unassigned"));
        } else {
            current->setText({});
        }
    }

    bool KeymapWindow::capture(const Key &key) {
        if (!captureIndex || !hasWindowFocus()) {
            return false;
        }
        auto input = key;
        if (input.code == KeyCode::keypadEnter) {
            input.code = KeyCode::enter;
        }
        if (const auto chord = KeyChord::fromInput(input)) {
            switch (Keymap::instance().setChord(*captureIndex, chord)) {
            case ShortcutUpdate::SAVED:
                showCurrent();
                break;
            case ShortcutUpdate::CONFLICT:
                status->setText(_T("etabli_keymap_conflict"));
                break;
            case ShortcutUpdate::SAVE_FAILED:
                status->setText(_T("etabli_keymap_save_failed"));
                break;
            }
        } else {
            status->setText(_T("etabli_keymap_invalid"));
        }
        return true;
    }
}
