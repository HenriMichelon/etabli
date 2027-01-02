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

export module etabli.ui.dialog;

import std;
import etabli.ui.icon_theme;
import etabli.native_window;
import etabli.preferences_store;
import etabli.resources.font;
import etabli.window_event;
import etabli.ui.core;
import etabli.ui.directory_views;
import etabli.ui.ruler_popup;

export namespace etabli::ui {

    enum class OpenFileDialogMode { NATIVE, INTEGRATED };

    struct FileChooserViewOptions {
        DirectoryViewsStyle style;
        DirectoryColumnStyle columns;
        RulerPopupStyle zoomStyle;
        std::shared_ptr<Style> windowStyle;
        std::shared_ptr<Font> interfaceFont;
        std::shared_ptr<const IconTheme> iconTheme;
        std::string toolbarResource;
        std::string buttonResource;
        std::string navigationIconResource;
        std::string actionButtonResource;
        std::string iconResource;
        std::string scrollResource;
        std::string scrollTrackResource;
        std::string scrollThumbResource;
        std::string showIcons;
        std::string showList;
        std::string zoomLabel;
        std::string hiddenLabel;
        std::string preferencesLabel;
        std::string backLabel;
        std::string forwardLabel;
        std::string parentLabel;
        std::string refreshLabel;
        float width{};
        float height{};
        float contentPadding{};
        std::optional<float> scrollWidthPixels;
        float iconStrokeWidth{};
        float iconScale{1.0f};
        float filterHeight{};
        float minZoom{};
        float maxZoom{};
        float zoomStep{};
        std::function<bool(const Key &)> matchesToggleHiddenFiles;
    };

    struct OpenFileDialogOptions {
        OpenFileDialogMode mode{OpenFileDialogMode::INTEGRATED};
        std::string selectLabel;
        std::string cancelLabel;
        std::string resource;
        std::string saveLabel;
        std::string iconThemeId;
        std::string cursorThemeId;
        std::optional<FileChooserViewOptions> directoryViews;
        std::optional<PreferencesStore> viewPreferences;
        std::function<bool()> openOnDoubleClick;
        std::function<void(std::shared_ptr<NativeWindow>)> registerDetachedWindow;
    };

    /**
     * %A modal asynchronous dialog opening a file or a directory.
     */
    class OpenFileDialog {
    public:
        /**
         * Callback called with the selected file or directory, or with an empty string if the
         * user cancelled the dialog or if the dialog can't be displayed.
         */
        using SelectCallback = std::function<void(const std::string &path)>;

        // Empty for the native backend
        using Cancel = std::function<void()>;

        /**
         * %A type of file displayed by the file dialogs.
         */
        struct Filter {
            //! Name displayed by the dialog
            std::string name;
            //! Extensions separated by a semicolon (eg "json;assets")
            std::string patterns;
        };

        static Cancel openFile(
            const Window &parent,
            const OpenFileDialogOptions &options,
            const SelectCallback &callback,
            const std::vector<Filter> &filters = {},
            const std::string &defaultLocation = "",
            const std::string &title = "");

        static Cancel openDirectory(
            const Window &parent,
            const OpenFileDialogOptions &options,
            const SelectCallback &callback,
            const std::string &defaultLocation = "",
            const std::string &title = "");

        static Cancel saveFile(
            const Window &parent,
            const OpenFileDialogOptions &options,
            const SelectCallback &callback,
            const std::string &defaultLocation = "",
            const std::string &suggestedName = "",
            const std::string &title = "");

        /**
         * Displays a dialog selecting an existing file.
         * @param parent Window the dialog is modal to.
         * @param callback Called with the selected file.
         * @param filters Types of file displayed by the dialog, all the files if empty.
         * @param defaultLocation Directory or file initially displayed.
         * @param title Dialog title or empty for the native default
         */
        static void openFile(
            const NativeWindow &parent,
            const SelectCallback &callback,
            const std::vector<Filter> &filters = {},
            const std::string &defaultLocation = "",
            const std::string &title = "");

        /**
         * Displays a dialog selecting an existing directory.
         * @param parent Window the dialog is modal to.
         * @param callback Called with the selected directory.
         * @param defaultLocation Directory initially displayed.
         * @param title Dialog title or empty for the native default.
         */
        static void openDirectory(
            const NativeWindow &parent,
            const SelectCallback &callback,
            const std::string &defaultLocation = "",
            const std::string &title = "");
    };

}
