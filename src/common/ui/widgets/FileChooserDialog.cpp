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

module;
#ifdef _WIN32
#include <windows.h>
#endif

module etabli.ui.file_chooser_dialog;

import std;
import etabli.ui.icon_theme;
import etabli.utils;
import etabli.common_preferences;
import etabli.ui.theme_document;
import etabli.ui.monospace_font;
import etabli.ui.key_chord;
import etabli.ui.default_font;
import etabli.ui.table;
import etabli.ui.scroll_bar;
import etabli.ui.ruler_popup;
import etabli.ui.panel;
import etabli.ui.icon_svg;
import etabli.ui.icon_grid;
import etabli.ui.directory_views;
import etabli.ui.name_filter;
import etabli.ui.button;
import etabli.native_window;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.json;
import etabli.locale;
import etabli.log;
import etabli.preferences_store;
import etabli.resources.font;
import etabli.renderers.vector_2d;
import etabli.types;
import etabli.window_backend;
import etabli.window_event;
import etabli.ui.alignment;
import etabli.ui.box;
import etabli.ui.check_box;
import etabli.ui.check_widget;
import etabli.ui.value_select;
import etabli.ui.core;
import etabli.ui.confirm_dialog;
import etabli.ui.dialog;
import etabli.ui.dialog_box;
import etabli.ui.event;
import etabli.ui.selection;
import etabli.ui.text;
import etabli.ui.text_edit;
import etabli.ui.text_input_dialog;
import etabli.ui.tree_view;
import etabli.ui.floating_window;
import etabli.ui.form_window;

namespace etabli::ui {

    namespace {

        ThemeDocument loadChooserTheme(
            std::string_view iconThemeId,
            std::string_view cursorThemeId) {
            constexpr auto defaultTheme = "etabli3d";
            try {
                return ThemeDocument::load(CommonPreferences{}.getTheme(), iconThemeId, cursorThemeId);
            } catch (const std::exception &error) {
                Log::warning("Could not load file chooser theme: ", error.what());
                return ThemeDocument::load(defaultTheme);
            }
        }

        std::string withColor(
            std::string resource,
            const std::optional<Color> &color) {
            if (color) {
                resource += ";color=" + ThemeDocument::formatColor(*color);
            }
            return resource;
        }

        std::string sizeResource(
            float width,
            float height) {
            return std::format("width={};height={}", width, height);
        }

        FileChooserViewOptions createFileChooserAppearance(const ThemeDocument &theme) {
            Locale::load("common");
            const auto root = theme.getRoot();
            const auto desktop = root["etabli"];
            const auto layout = desktop["layout"];
            const auto chrome = desktop["chrome"];
            const auto colors = root["colors"];
            const auto grid = layout.getFloat2("desktopIconSize", {138.0f, 92.0f});
            const auto glyph = layout.getFloat2("glyphSize", {54.0f, 54.0f});
            const auto bounds = layout["categoryInitialRect"];
            const auto row = theme.size("barHeight");
            const auto icon = theme.size("icon");
            const auto selection = ThemeDocument::readColor(colors["selection"]);
            const auto scrollWidth = layout.getFloat("categoryScrollWidth", 20.0f);
            const auto titleButton = layout.getFloat2("categoryCloseButtonSize", {18.0f, 18.0f})[1];
            const auto titleIcon = layout.getFloat2("categoryCloseIconSize", {11.0f, 11.0f})[1];
            const auto listFont = createMonospaceFont();
            const auto interfaceFont = createDefaultFont();
            const auto edgeWidth = theme.fontSdfThreshold("sdfEdgeWidth").value_or(1.0f);
            if (const auto threshold = theme.fontSdfThreshold("monospaceSdfThreshold")) {
                listFont->setOutlineThreshold(*threshold);
            }
            if (const auto threshold = theme.fontSdfThreshold("interfaceSdfThreshold")) {
                interfaceFont->setOutlineThreshold(*threshold);
            }
            listFont->setSdfEdgeWidth(edgeWidth);
            interfaceFont->setSdfEdgeWidth(edgeWidth);

            return {
                .style =
                    {
                        .icons =
                            {
                                .itemWidth = grid[0],
                                .itemHeight = grid[1],
                                .itemPadding = theme.size("compactPadding"),
                                .itemResource = withColor(
                                    sizeResource(grid[0], grid[1]) +
                                        ";style=" + chrome.getString("desktopIcon", "FLAT"),
                                    selection),
                                .glyphWidth = glyph[0],
                                .glyphHeight = glyph[1],
                            },
                        .selectionResource = withColor("style=FLAT", selection),
                        .listFont = listFont,
                        .fontScale = theme.fontScale(),
                        .rowHeight = row,
                        .nameColumn = _T("file_chooser_name"),
                    },
                .columns =
                    {
                        .typeColumn = _T("file_chooser_type"),
                        .sizeColumn = _T("file_chooser_size"),
                        .dateColumn = _T("file_chooser_date"),
                        .typeWidth = row * 2.5f,
                        .sizeWidth = row * 2.5f,
                        .dateWidth = row * 4.0f,
                        .folderLabel = _T("file_chooser_folder"),
                        .fileLabel = _T("file_chooser_file"),
                        .sizeUnits =
                            {
                                _T("file_chooser_bytes"),
                                _T("file_chooser_kibibytes"),
                                _T("file_chooser_mebibytes"),
                                _T("file_chooser_gibibytes"),
                                _T("file_chooser_tebibytes"),
                                _T("file_chooser_pebibytes"),
                                _T("file_chooser_exbibytes"),
                            },
                        .decimalSeparator = _T("file_chooser_decimal_separator"),
                    },
                .zoomStyle =
                    {
                        .width = row * 2.0f / 3.0f,
                        .height = row * 5.0f,
                        .panelResource = withColor(
                            "style=" + chrome.getString("categoryFrame", "FLAT"),
                            ThemeDocument::readColor(desktop["colors"]["categoryFrameBackground"])),
                        .backgroundOpacity = 0.5f,
                    },
                .windowStyle = theme.createStyle(),
                .interfaceFont = interfaceFont,
                .iconTheme = theme.getIconTheme(),
                .toolbarResource = std::format("height={}", row),
                .buttonResource = sizeResource(row, row),
                .navigationIconResource = sizeResource(icon, icon),
                .actionButtonResource = sizeResource(titleButton, titleButton),
                .iconResource = sizeResource(titleIcon, titleIcon),
                .showIcons = _T("file_chooser_show_icons"),
                .showList = _T("file_chooser_show_list"),
                .zoomLabel = _T("file_chooser_zoom"),
                .hiddenLabel = _T("file_chooser_hidden"),
                .preferencesLabel = _T("file_chooser_preferences"),
                .backLabel = _T("file_chooser_back"),
                .forwardLabel = _T("file_chooser_forward"),
                .parentLabel = _T("file_chooser_parent"),
                .refreshLabel = _T("file_chooser_refresh"),
                .width = std::max(bounds[2].getFloat(440.0f), row * 12.0f + scrollWidth),
                .height = bounds[3].getFloat(360.0f),
                .contentPadding = layout.getFloat("categoryFramePadding", 0.0f),
                .iconStrokeWidth = theme.size("iconStrokeWidth"),
                .iconScale = theme.size("iconScale"),
                .filterHeight = layout.getFloat("categoryTitleHeight", row),
                .minZoom = 50.0f,
                .maxZoom = 200.0f,
                .zoomStep = 5.0f,
                .matchesToggleHiddenFiles = [](const Key &key) { return KeyChord{U'H', {.ctrl = true}}.matches(key); },
            };
        }

        std::string chooserLabel(
            const std::string &label,
            const char *key) {
            if (!label.empty()) {
                return label;
            }
            Locale::load("common");
            return _T(key);
        }

        FileChooserViewState loadViewState(const std::optional<PreferencesStore> &preferences) {
            FileChooserViewState state;
            if (!preferences) {
                return state;
            }
            try {
                const auto document = preferences->load();
                const auto root = document.getRoot()["fileChooser"];
                state.listView = root.getBoolean("listView", state.listView);
                const auto zoom = root.getFloat("zoom", state.zoom);
                if (std::isfinite(zoom)) {
                    state.zoom = zoom;
                }
                state.showHiddenFiles = root.getBoolean("showHiddenFiles", state.showHiddenFiles);
                const auto width = root.getFloat("width", state.width);
                const auto height = root.getFloat("height", state.height);
                if (std::isfinite(width) && width > 0.0f) {
                    state.width = width;
                }
                if (std::isfinite(height) && height > 0.0f) {
                    state.height = height;
                }
            } catch (const std::exception &error) {
                Log::warning("Could not load file chooser preferences: ", error.what());
            }
            return state;
        }

        float layoutSize(
            const Window &parent,
            const std::string &name,
            const float fallback) {
            const auto value = parent.getStyle().getOption(name);
            float size{};
            const auto result = std::from_chars(value.data(), value.data() + value.size(), size);
            if (result.ec == std::errc{} && result.ptr == value.data() + value.size() && std::isfinite(size) &&
                size > 0.0f) {
                return size;
            }
            return fallback;
        }

        FileChooserPresentation prepareChooser(
            const Window &parent,
            const OpenFileDialogOptions &options,
            const std::string &title,
            FileChooserAction action) {
            const auto theme = loadChooserTheme(options.iconThemeId, options.cursorThemeId);
            auto frame = theme.createWorkbenchWindowStyle();
            if (!options.resource.empty()) {
                frame.frameResource += ";" + options.resource;
            }
            auto state = loadViewState(options.viewPreferences);
            std::optional<FileChooserViewOptions> views;
            if (action == FileChooserAction::SAVE_FILE) {
                frame.scrollStyle.reset();
                frame.sideRailResource.clear();
            } else {
                views = options.directoryViews ? *options.directoryViews : createFileChooserAppearance(theme);
                if (options.directoryViews) {
                    if (!views->scrollResource.empty()) {
                        frame.sideRailResource = views->scrollResource;
                    }
                    if (!views->scrollTrackResource.empty()) {
                        frame.scrollStyle->trackResource = views->scrollTrackResource;
                    }
                    if (!views->scrollThumbResource.empty()) {
                        frame.scrollStyle->thumbResource = views->scrollThumbResource;
                    }
                    if (views->scrollWidthPixels) {
                        frame.scrollStyle->widthPixels = views->scrollWidthPixels;
                    }
                }
                state.zoom = std::clamp(state.zoom, views->minZoom / 100.0f, views->maxZoom / 100.0f);
            }
            const auto width = state.width > 0.0f             ? state.width
                               : views && views->width > 0.0f ? views->width
                                                              : layoutSize(parent, "file_chooser_width", 360.0f);
            const auto height = state.height > 0.0f             ? state.height
                                : views && views->height > 0.0f ? views->height
                                                                : layoutSize(parent, "file_chooser_height", 440.0f);
            const auto canvasHeight = parent.getRenderer().getCanvasHeight();
            const auto row = theme.size("barHeight");
            return {
                .window =
                    {
                        .title = title,
                        .initialRect =
                            {(VECTOR_2D_SCREEN_SIZE - width) / 2.0f, (canvasHeight - height) / 2.0f, width, height},
                        .workspace = {0.0f, 0.0f, VECTOR_2D_SCREEN_SIZE, canvasHeight},
                        .minimumWidth = 9.0f * row,
                        .minimumHeight = 5.0f * row,
                        .modal = true,
                    },
                .frame = std::move(frame),
                .views = std::move(views),
                .state = state,
                .actionRowHeight = row,
            };
        }

        void sizeField(TextEdit &field) {
            float width, height;
            field.getFont()->getSize("X", field.getFontScale(), width, height);
            field.setSize(0.0f, height + 2.0f * TextInputDialog::DEFAULT_EDIT_PADDING);
        }

    }

    FileChooserDialog::FileChooserDialog(
        const Window &parent,
        const OpenFileDialogOptions &options,
        const OpenFileDialog::SelectCallback &callback,
        const std::vector<OpenFileDialog::Filter> &filters,
        const std::string &defaultLocation,
        const std::string &title,
        const FileChooserAction action,
        const std::string &suggestedName)
        : FileChooserDialog(
              prepareChooser(
                  parent,
                  options,
                  title,
                  action),
              options,
              callback,
              filters,
              defaultLocation,
              action,
              suggestedName) {}

    FileChooserDialog::FileChooserDialog(
        FileChooserPresentation presentation,
        const OpenFileDialogOptions &options,
        const OpenFileDialog::SelectCallback &callback,
        const std::vector<OpenFileDialog::Filter> &filters,
        const std::string &defaultLocation,
        FileChooserAction action,
        const std::string &suggestedName)
        : FormWindow(
              std::move(presentation.window),
              std::move(presentation.frame),
              0.0f),
          callback(callback ? callback : [](const std::string &) {}),
          filters(filters),
          openOnDoubleClick(options.openOnDoubleClick),
          directory(std::filesystem::u8path(defaultLocation)),
          action(action),
          suggestedName(suggestedName),
          selectLabel(
              action == FileChooserAction::SAVE_FILE ? chooserLabel(
                                                           options.saveLabel,
                                                           "file_chooser_save")
                                                     : chooserLabel(
                                                           options.selectLabel,
                                                           "file_chooser_select")),
          cancelLabel(chooserLabel(
              options.cancelLabel,
              "file_chooser_cancel")),
          actionRowHeight(presentation.actionRowHeight),
          showHiddenFiles(presentation.state.showHiddenFiles),
          viewOptions(std::move(presentation.views)),
          viewPreferences(options.viewPreferences),
          viewState(presentation.state),
          savedViewState(viewState) {}

    void FileChooserDialog::setMultipleSelection(
        const std::function<void(const std::vector<std::string> &)> &callback) {
        multipleCallback = callback;
    }

    void FileChooserDialog::setFileFilter(const std::function<bool(const std::filesystem::path &)> &filter) {
        fileFilter = filter;
    }

    void FileChooserDialog::setNativeResizeScale(Point2D unitsPerPixel) { nativeResizeScale = unitsPerPixel; }

    void FileChooserDialog::setToggleHiddenFilesShortcut(const std::function<bool(const Key &)> &matches) {
        if (viewOptions) {
            viewOptions->matchesToggleHiddenFiles = matches;
        }
    }

    void FileChooserDialog::_eventAttach() {
        if (viewOptions) {
            const auto &options = *viewOptions;
            if (options.windowStyle) {
                setStyle(options.windowStyle);
            }
            if (options.interfaceFont) {
                setFont(options.interfaceFont);
                setFontScale(options.style.fontScale);
            }
        }
        if (nativeResizeScale && nativeResizeScale->x > 0.0f) {
            const auto scale = getRenderer().getPixelSize().x / nativeResizeScale->x;
            if (scale > 0.0f) {
                horizontalScale = scale;
            }
        }
        FormWindow::_eventAttach();
    }

    void FileChooserDialog::onAttach() {
        FormWindow::onAttach();
        if (viewOptions) {
            const auto &options = *viewOptions;
            setTitleActions(
                {
                    .iconTheme = options.iconTheme,
                    .buttonResource = options.actionButtonResource,
                    .iconResource = options.iconResource,
                    .preferencesLabel = options.preferencesLabel,
                    .zoomLabel = options.zoomLabel,
                    .showIconsLabel = options.showIcons,
                    .showListLabel = options.showList,
                    .fallbackHeight = options.filterHeight,
                    .iconScale = options.iconScale,
                    .iconStrokeWidth = options.iconStrokeWidth,
                },
                viewState.listView,
                [this](WindowDecorationAction action, const Rect &anchor) {
                    switch (action) {
                    case WindowDecorationAction::preferences:
                        openPreferences(anchor);
                        break;
                    case WindowDecorationAction::zoom:
                        toggleZoom(anchor);
                        break;
                    case WindowDecorationAction::toggleView:
                        setListView(!viewState.listView);
                        saveViewState();
                        break;
                    }
                });
        }
        lastSize = currentSize();
        subscribe(UIEvent::OnClose, id, [this](const auto &) { cancel(); });
        subscribe(FloatingWindow::OnGeometryCommitted, id, [this](const auto &) { saveViewState(); });
    }

    void FileChooserDialog::onShow() {
        if (location) {
            return;
        }
        auto &content = getForm();
        const auto buttonBar = createFormRow(actionRowHeight, Alignment::BOTTOM);
        scaleWidth(createFormButton(*buttonBar, 3.0f * actionRowHeight, selectLabel, [this] { choose(0); }).button);
        if (!viewOptions) {
            const auto hiddenFiles = buttonBar->create<CheckBox>(Alignment::LEFTCENTER);
            hiddenFiles->setName("hidden_files");
            hiddenFiles->setState(showHiddenFiles ? CheckWidget::CHECK : CheckWidget::UNCHECK);
            buttonBar->create<Text>(Alignment::LEFTCENTER, "Hidden files");
            subscribe(UIEvent::OnStateChange, hiddenFiles->id, [this, hiddenFiles](const auto &) {
                const auto enabled = hiddenFiles->getState() == CheckWidget::CHECK;
                if (showHiddenFiles != enabled) {
                    toggleHiddenFiles();
                }
            });
            location = content.create<TextEdit>(Alignment::TOP);
            location->setName("location");
            sizeField(*location);
        }
        if (action == FileChooserAction::SAVE_FILE) {
            filename = content.create<TextEdit>(Alignment::BOTTOM, suggestedName);
            filename->setName("filename");
            sizeField(*filename);
            filename->setFocus();
        }
        if (viewOptions) {
            createDirectoryViews();
        } else {
            tree = content.create<TreeView>(Alignment::FILL);
            tree->setName("entries");
            if (multipleCallback) {
                tree->setSelectionMode(SelectionMode::MULTI);
            }
            connectDirectoryClicks(*tree);
            subscribe(UIEvent::OnSelectItem, tree->id, [this](const EventMessage<UIEventItem> &event) {
                if (filename && event.payload.item) {
                    const auto &entry = event.payload.item->getUserData<DirectoryEntry>();
                    if (!entry.folder) {
                        const auto name = entry.path.filename().u8string();
                        filename->setText({name.begin(), name.end()});
                    }
                }
            });
        }

        std::error_code error;
        std::filesystem::path initialFile;
        if (std::filesystem::is_regular_file(directory, error)) {
            initialFile = std::filesystem::canonical(directory, error);
            const auto parent = directory.parent_path();
            directory = parent;
        }
        if (!std::filesystem::is_directory(directory, error)) {
            directory = std::filesystem::current_path(error);
        }
        showDirectory(directory);
        if (viewOptions) {
            const auto entry = std::ranges::find(visibleEntries, initialFile, &DirectoryEntry::path);
            if (entry != visibleEntries.end()) {
                const auto index = static_cast<int32>(entry - visibleEntries.begin());
                if (viewState.listView) {
                    views.list->setSelectedRow(index);
                } else {
                    views.icons->setSelectedIndex(index);
                }
            }
            activeView().setFocus();
        } else if (!initialFile.empty()) {
            for (const auto &item : tree->getItems()) {
                const auto &entry = item->getUserData<DirectoryEntry>();
                if (entry.path == initialFile) {
                    tree->select(item);
                    break;
                }
            }
        }
    }

    Point2D FileChooserDialog::currentSize() const {
        if (nativeResizeScale) {
            const auto size = getNativeWindow().getClientSize();
            return {size.width * nativeResizeScale->x, size.height * nativeResizeScale->y};
        }
        return {getWidth(), getHeight()};
    }

    void FileChooserDialog::onResize() {
        if (!lastSize) {
            return;
        }
        const auto size = currentSize();
        if (size.x <= 0.0f || size.y <= 0.0f || (size.x == lastSize->x && size.y == lastSize->y)) {
            return;
        }
        viewState.width = size.x;
        viewState.height = size.y;
        lastSize = size;
        if (nativeResizeScale && nativeResizeScale->x > 0.0f) {
            const auto scale = getRenderer().getPixelSize().x / nativeResizeScale->x;
            if (scale > 0.0f && scale != horizontalScale) {
                const auto ratio = scale / horizontalScale;
                horizontalScale = scale;
                for (const auto &scaled : scaledWidgets) {
                    if (const auto widget = scaled.lock()) {
                        widget->setWidth(widget->getRequestedWidth() * ratio);
                    }
                }
                if (views.list) {
                    for (int32 column = 1; column < views.list->getColumnCount(); ++column) {
                        views.list->setColumnWidth(column, views.list->getColumnWidth(column) * ratio);
                    }
                }
            }
        }
    }

    void FileChooserDialog::scaleWidth(const std::shared_ptr<Widget> &widget) {
        widget->setWidth(widget->getRequestedWidth() * horizontalScale);
        if (nativeResizeScale) {
            scaledWidgets.emplace_back(widget);
        }
    }

    void FileChooserDialog::onDetach() {
        saveViewState();
        nameFilter.detach();
        if (const auto popup = zoomPopup.lock()) {
            popup->close();
        }
        FormWindow::onDetach();
        if (const auto reply = std::exchange(multipleCallback, {})) {
            reply({});
        }
        if (const auto reply = std::exchange(callback, {})) {
            reply({});
        }
    }

    bool FileChooserDialog::onShortcutKey(const Key &key) {
        if (viewOptions &&
            (nameFilter.hasFocus() || (key.code == KeyCode::tab && getFocusedWidget().get() == &activeView())) &&
            DirectoryViews::navigateSelection(key, viewState.listView, *views.icons, *views.list)) {
            return true;
        }
        if (viewOptions && viewOptions->matchesToggleHiddenFiles && viewOptions->matchesToggleHiddenFiles(key)) {
            toggleHiddenFiles();
            return true;
        }
        return FormWindow::onShortcutKey(key);
    }

    bool FileChooserDialog::onKeyDown(const KeyCode key) {
        if (key == KeyCode::escape && nameFilter.clear()) {
            return true;
        }
        if ((key != KeyCode::enter && key != KeyCode::keypadEnter) || !location) {
            return FormWindow::onKeyDown(key);
        }
        if (getFocusedWidget() != location) {
            choose(0);
            return true;
        }
        const auto path = std::filesystem::u8path(location->getText());
        if (!path.empty() && showDirectory(directory / path)) {
            if (viewOptions) {
                activeView().setFocus();
            } else {
                tree->setFocus();
            }
        }
        return true;
    }

    bool FileChooserDialog::onTextInput(const std::string &text) {
        return viewOptions && nameFilter.input(*this, text);
    }

    void FileChooserDialog::onUnhandledTextInput(const std::string &text) { onTextInput(text); }

    void FileChooserDialog::createDirectoryViews() {
        auto &content = getForm();
        const auto &options = *viewOptions;
        content.setPadding(options.contentPadding);
        const auto bar = content.create<Box>(options.toolbarResource, Alignment::TOP);
        bar->setDrawBackground(false);
        const auto addIcon = [&](const std::shared_ptr<Button> &button,
                                 const std::string &resource,
                                 const char *icon,
                                 const std::string &label) {
            button->setName(label);
            const auto glyph = button->create<IconSVG>(
                resource,
                Alignment::CENTER,
                options.iconTheme->resolve(icon).string(),
                options.iconStrokeWidth);
            scaleWidth(glyph);
            glyph->setScale(options.iconScale);
            return glyph;
        };
        const auto addNavigation = [&](const char *icon, const std::string &label, auto action) {
            const auto button = bar->create<Button>(options.buttonResource, Alignment::LEFTCENTER);
            scaleWidth(button);
            addIcon(button, options.navigationIconResource, icon, label);
            subscribe(UIEvent::OnClick, button->id, [action](const auto &) { action(); });
        };
        addNavigation("arrow-left.svg", options.backLabel, [this] { stepHistory(-1); });
        addNavigation("arrow-right.svg", options.forwardLabel, [this] { stepHistory(1); });
        addNavigation("arrow-up.svg", options.parentLabel, [this] { showDirectory(directory.parent_path()); });
        addNavigation("refresh.svg", options.refreshLabel, [this] { showDirectory(directory); });

        location = bar->create<TextEdit>(Alignment::FILL);
        location->setName("location");

        nameFilter.attach(*this, content, options.filterHeight, [this] {
            refreshDirectoryViews(true);
            scroll->setValue(0.0f);
        });
        const auto pane = content.create<Panel>(Alignment::FILL);
        pane->setDrawBackground(false);
        pane->skipInvisibleChildren(true);
        scroll = getScrollBar();
        views.create(*pane, options.style, scroll, bool(multipleCallback), viewState.listView);
        if (nativeResizeScale) {
            views.icons->setReferencePixelWidth(nativeResizeScale->x);
        }
        views.setZoom(options.style, viewState.zoom);
        views.list->setRowOpensOnClick([this](int32 row) {
            return row >= 0 && static_cast<std::size_t>(row) < visibleEntries.size() && visibleEntries[row].folder;
        });
        auto columns = options.columns;
        columns.typeWidth *= horizontalScale;
        columns.sizeWidth *= horizontalScale;
        columns.dateWidth *= horizontalScale;
        DirectoryViews::addColumns(*views.list, columns);
        subscribe(UIEvent::OnSortColumn, views.list->id, [this](const auto &) {
            const DirectorySort selected{
                views.list->getSortedColumn(),
                views.list->getSortOrder() == Table::SortOrder::DESCENDING,
            };
            if (selected.column != Table::NO_COLUMN && selected != directorySort && !directory.empty()) {
                directorySort = selected;
                DirectoryViews::saveSort(directory, directorySort);
                refreshDirectoryViews(true);
            }
        });
        connectDirectoryClicks(*views.icons);
        connectDirectoryClicks(*views.list);
    }

    void FileChooserDialog::connectDirectoryClicks(const Widget &view) {
        subscribe(UIEvent::OnClickItem, view.id, [this](const EventMessage<UIEventClickItem> &event) {
            const auto &click = event.payload;
            if (!click.item || (multipleCallback && (click.modifiers.ctrl || click.modifiers.shift))) {
                return;
            }
            const auto *entry = std::any_cast<DirectoryEntry>(&click.item->getUserData());
            const auto requireDoubleClick = openOnDoubleClick && openOnDoubleClick();
            if (!entry || (requireDoubleClick && !click.doubleClick)) {
                return;
            }
            if (entry->folder) {
                showDirectory(entry->path);
            } else if (requireDoubleClick && action == FileChooserAction::OPEN_FILE) {
                choose(0);
            }
        });
    }

    void FileChooserDialog::refreshDirectoryViews(bool preserveSelection) {
        const auto &options = *viewOptions;
        std::set<std::filesystem::path> selected;
        if (preserveSelection) {
            const auto &indices = viewState.listView ? views.list->getSelectedIndices()
                                                     : views.icons->getSelectedIndices();
            for (const auto index : indices) {
                if (index >= 0 && static_cast<std::size_t>(index) < visibleEntries.size()) {
                    selected.insert(visibleEntries[index].path);
                }
            }
        }
        DirectoryViews::sortEntries(directoryEntries, directorySort.column, directorySort.descending);
        visibleEntries.clear();
        std::set<int32> selection;
        std::vector<IconGridItem> icons;
        for (const auto &entry : directoryEntries) {
            const auto name = entry.label.empty() ? entry.path.filename().u8string() : entry.label;
            const std::string label{name.begin(), name.end()};
            if (entry.label.empty() && !nameFilter.matches(label)) {
                continue;
            }
            if (selected.contains(entry.path)) {
                selection.insert(static_cast<int32>(visibleEntries.size()));
            }
            visibleEntries.push_back(entry);
            if (!viewState.listView) {
                icons.push_back({
                    label,
                    options.iconTheme->resolve(entry.folder ? "etabli-folder.svg" : "etabli-file.svg").string(),
                    entry,
                    entry.folder,
                });
            }
        }
        const auto primary = selection.empty() ? -1 : *selection.begin();
        if (viewState.listView) {
            views.list->setRowModel(
                static_cast<int32>(visibleEntries.size()),
                [this](int32 row, int32 column) -> std::shared_ptr<Widget> {
                    const auto &entry = visibleEntries[row];
                    if (column == 0) {
                        const auto name = entry.label.empty() ? entry.path.filename().u8string() : entry.label;
                        const auto cell = std::make_shared<Text>(std::string{name.begin(), name.end()});
                        cell->setUserData(entry);
                        return cell;
                    }
                    const auto &columns = viewOptions->columns;
                    const auto extension = entry.path.extension().u8string();
                    const auto type = entry.folder        ? columns.folderLabel
                                      : extension.empty() ? columns.fileLabel
                                                          : std::string{extension.begin(), extension.end()};
                    return DirectoryViews::createDetailCell(column, type, entry.size, entry.modified, columns);
                },
                primary);
            views.list->setSelectedIndices(std::move(selection));
        } else {
            views.icons->setItems(std::move(icons), primary);
            views.icons->setSelectedIndices(std::move(selection));
        }
    }

    Widget &FileChooserDialog::activeView() const {
        return viewState.listView ? static_cast<Widget &>(*views.list) : *views.icons;
    }

    const DirectoryEntry *FileChooserDialog::selectedEntry() const {
        if (viewOptions) {
            const auto index = viewState.listView ? views.list->getSelectedRow() : views.icons->getSelectedIndex();
            return index >= 0 && static_cast<std::size_t>(index) < visibleEntries.size() ? &visibleEntries[index]
                                                                                         : nullptr;
        }
        const auto item = tree->getSelectedItem();
        return item ? std::any_cast<DirectoryEntry>(&item->getUserData()) : nullptr;
    }

    void FileChooserDialog::setListView(bool listView) {
        if (viewState.listView == listView) {
            return;
        }
        const auto indices = viewState.listView ? views.list->getSelectedIndices() : views.icons->getSelectedIndices();
        viewState.listView = listView;
        scroll->setValue(0);
        views.setListView(viewState.listView);
        refreshDirectoryViews(false);
        if (viewState.listView) {
            views.list->setSelectedIndices(indices);
        } else {
            views.icons->setSelectedIndices(indices);
        }
        updateTitleActionView(viewState.listView);
        activeView().setFocus();
    }

    void FileChooserDialog::toggleZoom(const Rect &anchor) {
        if (const auto popup = zoomPopup.lock()) {
            popup->close();
            zoomPopup.reset();
            return;
        }
        const auto &options = *viewOptions;
        const auto &origin = getRect();
        auto zoomStyle = options.zoomStyle;
        zoomStyle.width *= horizontalScale;
        const auto popup = std::make_shared<RulerPopup>(
            Rect{origin.x + anchor.x, origin.y + anchor.y, anchor.width, anchor.height},
            zoomStyle,
            options.zoomLabel,
            options.minZoom,
            options.maxZoom,
            viewState.zoom * 100.0f,
            options.zoomStep,
            [owner = weak_from_this()](float value) {
                if (const auto window = owner.lock(); window && window->isAttached()) {
                    auto &chooser = static_cast<FileChooserDialog &>(*window);
                    auto &options = *chooser.viewOptions;
                    chooser.viewState.zoom = value / 100.0f;
                    chooser.views.setZoom(options.style, chooser.viewState.zoom);
                    chooser.saveViewState();
                }
            });
        popup->inheritStyle(*this);
        zoomPopup = popup;
        getNativeWindow().addUiWindow(popup);
    }

    void FileChooserDialog::openPreferences(const Rect &anchor) {
        if (const auto active = zoomPopup.lock()) {
            active->close();
            zoomPopup.reset();
        }
        openViewPreferences(
            anchor,
            {viewState.listView, viewState.zoom, showHiddenFiles},
            [this](const FloatingWindowViewPreferences &preferences) { applyViewPreferences(preferences); });
    }

    void FileChooserDialog::applyViewPreferences(const FloatingWindowViewPreferences &preferences) {
        const auto hiddenChanged = showHiddenFiles != preferences.showHiddenFiles;
        showHiddenFiles = preferences.showHiddenFiles;
        if (viewState.zoom != preferences.zoom) {
            viewState.zoom = preferences.zoom;
            views.setZoom(viewOptions->style, viewState.zoom);
        }
        setListView(preferences.listView);
        if (hiddenChanged) {
            showDirectory(directory);
        }
        saveViewState();
    }

    void FileChooserDialog::toggleHiddenFiles() {
        showHiddenFiles = !showHiddenFiles;
        showDirectory(directory);
        saveViewState();
    }

    void FileChooserDialog::stepHistory(int offset) {
        const auto index = static_cast<std::ptrdiff_t>(historyIndex) + offset;
        if (index >= 0 && static_cast<std::size_t>(index) < history.size() && showDirectory(history[index], false)) {
            historyIndex = static_cast<std::size_t>(index);
        }
    }

    void FileChooserDialog::saveViewState() {
        viewState.showHiddenFiles = showHiddenFiles;
        if (!viewPreferences || viewState == savedViewState) {
            return;
        }
        try {
            viewPreferences->update([&](const JsonValue &documentRoot) {
                auto root = documentRoot["fileChooser"];
                if (!root.isObject()) {
                    root = documentRoot.setObject("fileChooser");
                }
                const auto saveChanged = [&](const char *key, auto value, auto saved) {
                    if (value != saved || !root[key].isValid()) {
                        root.set(key, value);
                    }
                };
                saveChanged("listView", viewState.listView, savedViewState.listView);
                saveChanged("zoom", viewState.zoom, savedViewState.zoom);
                saveChanged("showHiddenFiles", viewState.showHiddenFiles, savedViewState.showHiddenFiles);
                if (viewState.width > 0.0f) {
                    saveChanged("width", viewState.width, savedViewState.width);
                }
                if (viewState.height > 0.0f) {
                    saveChanged("height", viewState.height, savedViewState.height);
                }
            });
            savedViewState = viewState;
        } catch (const std::exception &error) {
            Log::warning("Could not save file chooser preferences: ", error.what());
        }
    }

    void FileChooserDialog::cancel() { finish({}); }

    bool FileChooserDialog::accepts(const std::filesystem::path &path) const {
        if (fileFilter && !fileFilter(path)) {
            return false;
        }
        if (filters.empty()) {
            return true;
        }
        const auto extension = path.extension().string();
        for (const auto &filter : filters) {
            for (const auto part : filter.patterns | std::views::split(';')) {
                const std::string_view pattern(part.begin(), part.end());
                if (pattern == "*" ||
                    (extension.starts_with('.') && std::string_view(extension).substr(1) == pattern)) {
                    return true;
                }
            }
        }
        return false;
    }

    bool FileChooserDialog::isHidden(const std::filesystem::path &path) {
        if (path.filename().u8string().starts_with(u8'.')) {
            return true;
        }
#ifdef _WIN32
        const auto attributes = GetFileAttributesW(path.c_str());
        return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_HIDDEN) != 0;
#else
        return false;
#endif
    }

    bool FileChooserDialog::showDirectory(
        const std::filesystem::path &path,
        bool recordHistory) {
        std::error_code error;
        const auto target = std::filesystem::canonical(path, error);
        if (error) {
            return false;
        }
        std::filesystem::directory_iterator entry(
            target,
            std::filesystem::directory_options::skip_permission_denied,
            error);
        if (error) {
            return false;
        }

        std::vector<DirectoryEntry> updated;
        for (; entry != std::filesystem::directory_iterator{} && !error; entry.increment(error)) {
            if (!showHiddenFiles && isHidden(entry->path())) {
                continue;
            }
            std::error_code typeError;
            const auto folder = entry->is_directory(typeError);
            if (!folder && (action == FileChooserAction::OPEN_DIRECTORY || !entry->is_regular_file(typeError) ||
                            !accepts(entry->path()))) {
                continue;
            }
            DirectoryEntry item{entry->path(), folder};
            if (viewOptions) {
                if (!folder) {
                    const auto size = entry->file_size(typeError);
                    if (!typeError) {
                        item.size = size;
                    }
                }
                const auto modified = entry->last_write_time(typeError);
                if (!typeError) {
                    item.modified = modified;
                }
            }
            updated.push_back(std::move(item));
        }
        if (viewOptions && recordHistory && (history.empty() || target != directory)) {
            if (!history.empty()) {
                history.resize(historyIndex + 1);
            }
            history.push_back(target);
            historyIndex = history.size() - 1;
        }
        const auto directoryChanged = directory != target;
        directory = target;
        const auto utf8 = directory.u8string();
        location->setText({utf8.begin(), utf8.end()});
        directorySort = DirectoryViews::loadSort(directory).value_or(DirectorySort{});
        if (viewOptions) {
            views.list->sort(
                directorySort.column,
                directorySort.descending ? Table::SortOrder::DESCENDING : Table::SortOrder::ASCENDING);
            if (directory.has_parent_path() && directory.parent_path() != directory) {
                updated.insert(updated.begin(), {directory.parent_path(), true, u8"../"});
            }
            directoryEntries = std::move(updated);
            if (directoryChanged) {
                scroll->setValue(0);
            }
            refreshDirectoryViews(!directoryChanged);
            return true;
        }
        DirectoryViews::sortEntries(updated, directorySort.column, directorySort.descending);
        tree->removeAllItems();
        if (directory.has_parent_path() && directory.parent_path() != directory) {
            addEntry({directory.parent_path(), true}, "../");
        }
        for (const auto &item : updated) {
            auto label = item.path.filename().u8string();
            if (item.folder) {
                label += u8"/";
            }
            addEntry(item, {label.begin(), label.end()});
        }
        return true;
    }

    void FileChooserDialog::addEntry(
        const DirectoryEntry &entry,
        const std::string &label) const {
        tree->addItem(std::make_shared<Text>(label))->setUserData(entry);
    }

    void FileChooserDialog::choose(const int button) {
        if (button == 1) {
            cancel();
            return;
        }
        if (action == FileChooserAction::SAVE_FILE) {
            chooseSavePath();
            return;
        }
        const auto *selected = selectedEntry();
        if (action != FileChooserAction::OPEN_DIRECTORY && selected && selected->folder) {
            showDirectory(selected->path);
            return;
        }
        if (multipleCallback && selected) {
            finishMultiple();
            return;
        }
        const auto path = selected ? selected->path : directory;
        std::error_code error;
        if (action == FileChooserAction::OPEN_DIRECTORY ? std::filesystem::is_directory(path, error)
                                                        : std::filesystem::is_regular_file(path, error)) {
            const auto utf8 = path.u8string();
            finish({utf8.begin(), utf8.end()});
        }
    }

    void FileChooserDialog::chooseSavePath() {
        const auto name = std::filesystem::u8path(filename->getText());
        if (name.empty() || name.has_root_path() || name.has_parent_path() || name == "." || name == "..") {
            filename->setFocus();
            return;
        }

        std::error_code error;
        if (!std::filesystem::is_directory(directory, error)) {
            return;
        }
        const auto target = directory / name;
        const auto status = std::filesystem::symlink_status(target, error);
        if (status.type() != std::filesystem::file_type::not_found &&
            (error || !std::filesystem::is_regular_file(target, error))) {
            return;
        }

        const auto utf8 = target.u8string();
        const std::string path{utf8.begin(), utf8.end()};
        if (!std::filesystem::exists(status)) {
            finish(path);
            return;
        }

        const auto confirmation = std::make_shared<ConfirmDialog>(
            "Replace file",
            "A file with this name already exists. Replace it?",
            std::vector<std::string>{"Replace", cancelLabel});
        confirmation->setOnClose(
            [chooser = weak_from_this(), dialog = std::weak_ptr{confirmation}, path](const int32 button) {
                if (const auto window = dialog.lock()) {
                    window->close();
                }
                if (const auto owner = chooser.lock(); owner && button == ConfirmDialog::BUTTON_CONFIRM) {
                    static_cast<FileChooserDialog &>(*owner).finish(path);
                }
            });
        const auto &bounds = getRect();
        confirmation->setPos(
            bounds.x + (bounds.width - confirmation->getWidth()) / 2.0f,
            bounds.y + (bounds.height - confirmation->getHeight()) / 2.0f);
        confirmation->add(static_cast<const Window &>(*this));
        confirmation->getDialog().setDefaultButton(1);
        confirmation->show();
    }

    void FileChooserDialog::finishMultiple() {
        std::vector<std::string> paths;
        const auto append = [&](const DirectoryEntry &entry) {
            std::error_code error;
            if (action == FileChooserAction::OPEN_DIRECTORY ? std::filesystem::is_directory(entry.path, error)
                                                            : std::filesystem::is_regular_file(entry.path, error)) {
                const auto utf8 = entry.path.u8string();
                paths.emplace_back(utf8.begin(), utf8.end());
            }
        };
        if (viewOptions) {
            const auto &indices = viewState.listView ? views.list->getSelectedIndices()
                                                     : views.icons->getSelectedIndices();
            for (const auto index : indices) {
                if (index >= 0 && static_cast<std::size_t>(index) < visibleEntries.size()) {
                    append(visibleEntries[index]);
                }
            }
        } else {
            for (const auto &item : tree->getSelectedItems()) {
                append(item->getUserData<DirectoryEntry>());
            }
        }
        if (!paths.empty()) {
            const auto reply = std::exchange(multipleCallback, {});
            callback = {};
            hide();
            close();
            reply(paths);
        }
    }

    void FileChooserDialog::finish(const std::string &path) {
        if (const auto reply = std::exchange(multipleCallback, {})) {
            callback = {};
            hide();
            close();
            reply(path.empty() ? std::vector<std::string>{} : std::vector<std::string>{path});
        }
        if (const auto reply = std::exchange(callback, {})) {
            hide();
            close();
            reply(path);
        }
    }
}
