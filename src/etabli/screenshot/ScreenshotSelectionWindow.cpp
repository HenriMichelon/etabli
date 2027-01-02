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

module etabli.screenshot.selection_window;

import std;
import etabli.app.theme;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.locale;
import etabli.resources.image;
import etabli.resources.image_manager;
import etabli.resources.unique;
import etabli.screenshot.capture;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.floating_window;
import etabli.ui.image_selection;
import etabli.ui.panel;
import etabli.utils;
import etabli.window_event;

namespace etabli {
    namespace {
        ui::FloatingWindowStyle selectionStyle(const theme::Theme &appearance) {
            auto style = appearance.createWorkbenchWindowStyle();
            style.scrollStyle.reset();
            style.sideRailResource.clear();
            return style;
        }
    }

    ScreenshotSelectionWindow::ScreenshotSelectionWindow(
        Rect workspace,
        Rect rect,
        const theme::Theme &appearance,
        const std::filesystem::path &path,
        ScreenshotRegion desktop,
        std::optional<std::vector<ScreenshotRegion>> candidates)
        : ui::FloatingWindow{
              ui::FloatingWindowConfiguration{
                  .title = _T(candidates ? "etabli_screenshot_window" : "etabli_screenshot_rectangle"),
                  .initialRect = rect,
                  .workspace = workspace,
                  .minimumWidth = appearance.getLayout().categoryMinimumSize.width,
                  .minimumHeight = appearance.getLayout().categoryMinimumSize.height},
              selectionStyle(appearance)},
          desktop{desktop} {
        const auto utf8 = path.u8string();
        image = ctx().images.open(std::string{utf8.begin(), utf8.end()});
        if (candidates) {
            targets.emplace();
            for (const auto &candidate : *candidates) {
                const auto left = std::max(candidate.x, desktop.x);
                const auto top = std::max(candidate.y, desktop.y);
                const auto right = std::min(candidate.x + candidate.width, desktop.x + desktop.width);
                const auto bottom = std::min(candidate.y + candidate.height, desktop.y + desktop.height);
                if (right > left && bottom > top) {
                    targets->push_back(
                        {float(left - desktop.x) / desktop.width,
                         1.0f - float(bottom - desktop.y) / desktop.height,
                         float(right - left) / desktop.width,
                         float(bottom - top) / desktop.height});
                }
            }
        }
    }

    void ScreenshotSelectionWindow::onAttach() {
        ui::FloatingWindow::onAttach();
        picker = getContent().create<ui::ImageSelection>(
            ui::Alignment::FILL,
            *image,
            Color{1.0f, 1.0f, 1.0f, 1.0f},
            std::move(targets));
        subscribe(ui::ImageSelection::SELECTED, picker->id, [this](const auto &event) {
            const auto &rect = event.payload;
            const auto left = static_cast<int>(std::round(rect.x * desktop.width));
            const auto right = static_cast<int>(std::round((rect.x + rect.width) * desktop.width));
            const auto top = static_cast<int>(std::round((1.0f - rect.y - rect.height) * desktop.height));
            const auto bottom = static_cast<int>(std::round((1.0f - rect.y) * desktop.height));
            if (right > left && bottom > top) {
                ctx().events.push(SELECTED, {desktop.x + left, desktop.y + top, right - left, bottom - top}, id);
            }
        });
    }

    bool ScreenshotSelectionWindow::onMouseUp(
        MouseButton button,
        float x,
        float y) {
        return picker && picker->eventMouseUp(button, x, y);
    }
}
