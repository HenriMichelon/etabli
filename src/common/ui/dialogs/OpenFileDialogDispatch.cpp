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

module etabli.ui.dialog;

import std;
import etabli.context;
import etabli.deferred_actions;
import etabli.geometry_2d;
import etabli.renderers.vector_2d;
import etabli.ui.floating_window;
import etabli.window_event;
import etabli.window_handles;
import etabli.native_window;
import etabli.ui.core;
import etabli.ui.file_chooser_dialog;

namespace etabli::ui {

    namespace {

        OpenFileDialog::Cancel showChooser(
            const Window &parent,
            const OpenFileDialogOptions &options,
            const OpenFileDialog::SelectCallback &callback,
            const std::vector<OpenFileDialog::Filter> &filters,
            const std::string &defaultLocation,
            const std::string &title,
            const FileChooserAction action,
            const std::string &suggestedName = "") {
            const auto detached = options.registerDetachedWindow ? std::make_shared<std::weak_ptr<NativeWindow>>()
                                                                 : nullptr;
            auto select = callback;
            if (detached) {
                select = [detached, callback](const std::string &path) {
                    if (!detached->expired()) {
                        ctx().defer.push([native = *detached] {
                            if (const auto window = native.lock()) {
                                window->close();
                            }
                        });
                    }
                    if (callback) {
                        callback(path);
                    }
                };
            }
            const auto dialog = std::make_shared<
                FileChooserDialog>(parent, options, select, filters, defaultLocation, title, action, suggestedName);
            dialog->inheritStyle(parent);
            auto &owner = parent.getNativeWindow();
            if (detached) {
                const auto pixels = parent.getRenderer().getPixelSize();
                const auto dimension = [](float units, float scale) {
                    return static_cast<int>(std::clamp(std::round(units / scale), 1.0f, 65535.0f));
                };
                NativeWindowConfiguration configuration;
                configuration.title = dialog->getTitle();
                configuration.system = owner.handles().system;
                configuration.appId = owner.getAppId();
                configuration.size = WindowSize{
                    dimension(dialog->getWidth(), pixels.x),
                    dimension(dialog->getHeight(), pixels.y)};
                configuration.resizable = dialog->isResizable();
                configuration.rendererConfiguration.canvasHeight = dialog->getHeight();
                configuration.rendererConfiguration.canvasUnitsPerPixel = dialog->getHeight() /
                                                                          configuration.size.height;
                auto native = std::make_shared<NativeWindow>(configuration);
                dialog->setNativeResizeScale(pixels);
                dialog->useNativeFrame();
                native->fitUiWindowToCanvas(dialog);
                native->addUiWindow(dialog);
                native->setCloseRequestHandler([chooser = std::weak_ptr{dialog}] {
                    if (const auto current = chooser.lock()) {
                        current->cancel();
                    }
                });
                dialog->show();
                native->activateUiWindow(dialog);
                native->activateFrom(owner);
                *detached = native;
                options.registerDetachedWindow(std::move(native));
            } else {
                owner.addUiWindow(dialog);
                dialog->show();
            }
            return [dialog = std::weak_ptr(dialog)] {
                if (const auto window = dialog.lock()) {
                    window->cancel();
                }
            };
        }

    }

    OpenFileDialog::Cancel OpenFileDialog::openFile(
        const Window &parent,
        const OpenFileDialogOptions &options,
        const SelectCallback &callback,
        const std::vector<Filter> &filters,
        const std::string &defaultLocation,
        const std::string &title) {
#ifdef _WIN32
        if (options.mode == OpenFileDialogMode::NATIVE) {
            openFile(parent.getNativeWindow(), callback, filters, defaultLocation, title);
            return {};
        }
#endif
        return showChooser(parent, options, callback, filters, defaultLocation, title, FileChooserAction::OPEN_FILE);
    }

    OpenFileDialog::Cancel OpenFileDialog::openDirectory(
        const Window &parent,
        const OpenFileDialogOptions &options,
        const SelectCallback &callback,
        const std::string &defaultLocation,
        const std::string &title) {
#ifdef _WIN32
        if (options.mode == OpenFileDialogMode::NATIVE) {
            openDirectory(parent.getNativeWindow(), callback, defaultLocation, title);
            return {};
        }
#endif
        return showChooser(parent, options, callback, {}, defaultLocation, title, FileChooserAction::OPEN_DIRECTORY);
    }

    OpenFileDialog::Cancel OpenFileDialog::saveFile(
        const Window &parent,
        const OpenFileDialogOptions &options,
        const SelectCallback &callback,
        const std::string &defaultLocation,
        const std::string &suggestedName,
        const std::string &title) {
        return showChooser(
            parent,
            options,
            callback,
            {},
            defaultLocation,
            title,
            FileChooserAction::SAVE_FILE,
            suggestedName);
    }
}
