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

module etabli.app.volumes_settings_window;

import std;
import etabli.app.events;
import etabli.app.file_operations;
import etabli.app.settings_window;
import etabli.app.storage_devices;
import etabli.app.theme;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.ui.alignment;
import etabli.ui.check_box;
import etabli.ui.check_widget;
import etabli.ui.core;
import etabli.ui.event;
import etabli.ui.form_window;
import etabli.ui.floating_window;
import etabli.ui.panel;
import etabli.ui.scroll_bar;
import etabli.ui.text;
import etabli.ui.value_select;

namespace etabli {
    VolumesSettingsWindow::VolumesSettingsWindow(
        Rect workspace,
        Rect rect,
        const theme::Theme &appearance)
        : SettingsWindow{
              _T("etabli_volumes_settings"),
              workspace,
              rect,
              appearance.getLayout().categoryMinimumSize.height,
              appearance} {}

    void VolumesSettingsWindow::onAttach() {
        SettingsWindow::onAttach();
        auto &form = getForm();
        form._setScrollChildren(true);
        getScrollBar()->setStep(appearance.getSettingsFieldHeight());
        subscribe(ui::UIEvent::OnResize, form.id, [this](const auto &) { updateScrollRange(); });
        subscribe(ui::UIEvent::OnValueChange, getScrollBar()->id, [this](const auto &) {
            getForm().setChildrenOffset(0.0f, getScrollPosition());
        });
    }

    void VolumesSettingsWindow::setVolumes(
        const std::vector<StorageDevice> &volumes,
        const std::map<
            std::string,
            bool> &visibility) {
        const auto position = getScrollPosition();
        checks.clear();
        getForm().removeAll();
        for (const auto &volume : volumes) {
            const auto row = createFormRow(appearance.getSettingsFieldHeight());
            const auto check = row->create<ui::CheckBox>(ui::Alignment::LEFTCENTER);
            checks.emplace(volume.id, check);
            const auto found = visibility.find(volume.id);
            const auto visible = found == visibility.end() ? volume.visibleByDefault : found->second;
            check->setState(visible ? ui::CheckWidget::CHECK : ui::CheckWidget::UNCHECK);
            auto label = volume.name;
            if (!volume.mountDevice.empty() && volume.mountDevice != label) {
                label += " (" + volume.mountDevice + ")";
            }
            bool firstMount = true;
            for (const auto &mountPoint : volume.mountPoints) {
                label += firstMount ? " — " : ", ";
                label += fileDisplayName(mountPoint);
                firstMount = false;
            }
            row->create<ui::Text>(ui::Alignment::LEFTCENTER, label);
            check->subscribe(
                ui::UIEvent::OnStateChange,
                check->id,
                [id = volume.id, weak = std::weak_ptr{check}](const auto &) {
                    if (const auto widget = weak.lock()) {
                        ctx().events.push(
                            VOLUME_VISIBILITY_CHANGED,
                            {id, widget->getState() == ui::CheckWidget::CHECK});
                    }
                });
        }
        updateScrollRange();
        setScrollPosition(position);
    }

    void VolumesSettingsWindow::setVolumeVisible(
        const std::string &id,
        bool visible) {
        const auto found = checks.find(id);
        if (found != checks.end()) {
            if (const auto check = found->second.lock()) {
                check->setState(visible ? ui::CheckWidget::CHECK : ui::CheckWidget::UNCHECK);
            }
        }
    }

    void VolumesSettingsWindow::updateScrollRange() {
        const auto &form = getForm();
        const auto height = form.getHeight() - 2.0f * (form.getVBorder() + form.getPadding());
        const auto rowsHeight = static_cast<float>(checks.size()) * appearance.getSettingsFieldHeight();
        getScrollBar()->setMax(std::max(0.0f, rowsHeight - height));
        getForm().setChildrenOffset(0.0f, getScrollPosition());
    }

    float VolumesSettingsWindow::getScrollPosition() const { return getScrollBar()->getValue(); }

    void VolumesSettingsWindow::setScrollPosition(float position) {
        getScrollBar()->setValue(position);
        getForm().setChildrenOffset(0.0f, getScrollPosition());
    }
}
