module etabli.screenshot.window;

import std;
import etabli.app.desktop_date_format;
import etabli.app.theme;
import etabli.screenshot.capture;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.json;
import etabli.ui.floating_window;
import etabli.ui.form_window;
import etabli.locale;
import etabli.log;
import etabli.preferences_store;
import etabli.resources.image;
import etabli.resources.image_manager;
import etabli.resources.unique;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
import etabli.ui.confirm_dialog;
import etabli.ui.dialog;
import etabli.ui.check_widget;
import etabli.ui.event;
import etabli.ui.image;
import etabli.ui.panel;
import etabli.ui.radio_button;
import etabli.ui.spin_box;
import etabli.ui.text;
import etabli.ui.text_edit;
import etabli.ui.value_select;
import etabli.window_event;
import etabli.utils;

namespace etabli {
    namespace {
        constexpr float buttonWidthInRows = 4.0f;
        constexpr int maximumDelay = 60;

        std::filesystem::path getScreenshotSaveDirectory() {
            try {
                const auto preferences = PreferencesStore{"etabli", "screenshot.json"}.load();
                const auto directory = std::filesystem::u8path(preferences.getRoot().getString("lastDirectory", ""));
                std::error_code error;
                if (!directory.empty() && std::filesystem::is_directory(directory, error)) {
                    return directory;
                }
            } catch (const std::exception &error) {
                Log::warning("Could not load screenshot preferences: ", error.what());
            }
            return getScreenshotPicturesDirectory();
        }

        ui::FloatingWindowStyle screenshotStyle(const theme::Theme &appearance) {
            auto style = appearance.createWorkbenchWindowStyle(getResourceDirectory() / "icons");
            style.scrollStyle.reset();
            style.sideRailResource.clear();
            return style;
        }
    }

    ScreenshotWindow::ScreenshotWindow(
        Rect workspace,
        Rect rect,
        const theme::Theme &appearance,
        ScreenshotOptions options,
        std::filesystem::path image,
        bool failed)
        : ui::FormWindow{
              ui::FloatingWindowConfiguration{
                  .title = _T("etabli_screenshot"),
                  .initialRect = rect,
                  .workspace = workspace,
                  .minimumWidth = 3 * buttonWidthInRows * appearance.getSettingsFieldHeight() +
                                  2 * appearance.getFormWindowPadding(),
                  .minimumHeight = appearance.getSettingsFieldHeight() * 11.0f,
                  .resizable = false},
              screenshotStyle(appearance),
              appearance.getFormWindowPadding()},
          appearance{appearance},
          options{options},
          image{std::move(image)},
          failed{failed} {}

    ScreenshotWindow::~ScreenshotWindow() {
        if (!opened) {
            removeScreenshot(image);
        }
    }

    ScreenshotOptions ScreenshotWindow::getOptions() const {
        auto result = options;
        if (delayField) {
            const auto committed = delayField->getValue();
            if (std::isfinite(committed)) {
                result.delay = static_cast<int>(std::round(committed));
            }
            if (const auto edit = delayField->getTextEdit()) {
                const auto &text = edit->getText();
                double value{};
                const auto end = text.data() + text.size();
                if (const auto parsed = std::from_chars(text.data(), end, value);
                    parsed.ec == std::errc{} && parsed.ptr == end && std::isfinite(value)) {
                    result.delay = static_cast<int>(std::round(std::clamp(value, 0.0, double(maximumDelay))));
                }
            }
        }
        return result;
    }

    void ScreenshotWindow::onAttach() {
        ui::FormWindow::onAttach();
        auto &content = getForm();
        const auto themeRowHeight = appearance.getSettingsFieldHeight();
        const auto fieldHeight = themeRowHeight * 1.35f;
        const auto delayWidth = themeRowHeight * 2.75f;
        const auto buttonWidth = themeRowHeight * buttonWidthInRows;
        const auto actions = createFormRow(themeRowHeight * 1.6f, ui::Alignment::BOTTOM);
        const auto addButton = [this, &actions, buttonWidth](const char *label, std::function<void()> action) {
            createFormButton(*actions, buttonWidth, _T(label), std::move(action));
        };

        if (!image.empty()) {
            const auto status = content.create<ui::Text>(ui::Alignment::BOTTOM);
            addButton("etabli_screenshot_save", [this, status] {
                const auto folder = getScreenshotSaveDirectory().u8string();
                const auto time = std::chrono::floor<std::chrono::seconds>(std::chrono::system_clock::now());
                const auto localTime = desktopLocalTime(time);
                const auto name = std::format(
                    "capture-{:04}-{:02}-{:02}_{:02}-{:02}-{:02}{}",
                    localTime.tm_year + 1900,
                    localTime.tm_mon + 1,
                    localTime.tm_mday,
                    localTime.tm_hour,
                    localTime.tm_min,
                    localTime.tm_sec,
                    image.extension().string());
                const auto title = _T("etabli_screenshot_save");
                ui::OpenFileDialog::saveFile(
                    *this,
                    {.cancelLabel = _T("etabli_trash_cancel"), .saveLabel = title},
                    [owner = weak_from_this(), status](const std::string &path) {
                        const auto window = owner.lock();
                        if (!window || window->isClosing() || path.empty()) {
                            return;
                        }
                        auto &screenshot = static_cast<ScreenshotWindow &>(*window);
                        const auto destination = std::filesystem::u8path(path);
                        std::error_code error;
                        std::filesystem::copy_file(
                            screenshot.image,
                            destination,
                            std::filesystem::copy_options::overwrite_existing,
                            error);
                        const char *failureMessage = "etabli_screenshot_save_failed";
                        if (error) {
                            Log::warning("Could not save screenshot to ", path, ": ", error.message());
                        } else {
                            status->setText(_T("etabli_screenshot_saved"));
                            try {
                                const auto folder = destination.parent_path().u8string();
                                const JsonDocument preferences;
                                preferences.getRoot().set("lastDirectory", std::string{folder.begin(), folder.end()});
                                PreferencesStore{"etabli", "screenshot.json"}.save(preferences);
                                return;
                            } catch (const std::exception &preferenceError) {
                                Log::warning("Could not save screenshot preferences: ", preferenceError.what());
                                failureMessage = "etabli_input_failed";
                            }
                        }

                        const auto dialog = std::make_shared<ui::ConfirmDialog>(
                            _T("etabli_screenshot_save"),
                            _T(failureMessage),
                            std::vector<std::string>{_T("etabli_logout_close")});
                        const auto &bounds = window->getRect();
                        dialog->setPos(
                            bounds.x + (bounds.width - dialog->getWidth()) / 2.0f,
                            bounds.y + (bounds.height - dialog->getHeight()) / 2.0f);
                        dialog->setOnClose([weak = std::weak_ptr{dialog}](auto) {
                            if (const auto confirmed = weak.lock()) {
                                confirmed->close();
                            }
                        });
                        dialog->add(*window);
                        dialog->show();
                    },
                    {folder.begin(), folder.end()},
                    name,
                    title);
            });
            addButton("etabli_open", [this, status] {
                try {
                    openScreenshotFile(image);
                    opened = true;
                    status->setText("");
                } catch (const std::exception &) {
                    status->setText(_T("etabli_launch_failed"));
                }
            });
            addButton("etabli_screenshot_again", [this] { ctx().events.push(RESTART, id); });
            try {
                const auto utf8 = image.u8string();
                previewImage = ctx().images.open(std::string{utf8.begin(), utf8.end()});
                const auto preview = content.create<ui::Image>(ui::Alignment::FILL, *previewImage, false, false);
                preview->setKeepAspectRatio();
            } catch (const std::exception &) {
                status->setText(_T("etabli_screenshot_preview_failed"));
            }
            return;
        }

        addButton("etabli_screenshot_capture", [this] { ctx().events.push(CAPTURE, getOptions(), id); });

        content.create<ui::Text>(ui::Alignment::TOP, _T("etabli_screenshot_mode"));
        constexpr std::array modes{
            std::pair{ScreenshotMode::SCREEN, "etabli_screenshot_screen"},
            std::pair{ScreenshotMode::WINDOW, "etabli_screenshot_window"},
            std::pair{ScreenshotMode::RECTANGLE, "etabli_screenshot_rectangle"}};
        const auto &style = content.getStyle();
        const auto foreground = style.getOption("color_foreground_up");
        const auto checkedColor = style.getOption("color_foreground_down");
        auto radioResource = std::string{};
        if (!foreground.empty() && foreground == checkedColor) {
            auto background = style.getOption("color_tree_background");
            if (background.empty() || background == checkedColor) {
                background = style.getOption("color_text");
            }
            if (!background.empty() && background != checkedColor) {
                radioResource = "color=" + background;
            }
        }
        std::array<std::shared_ptr<ui::RadioButton>, modes.size()> radios;
        std::array<std::shared_ptr<ui::Text>, modes.size()> labels;
        for (std::size_t index = 0; index < modes.size(); ++index) {
            const auto row = createFormRow(fieldHeight);
            auto &radio = radios[index];
            radio = row->create<ui::RadioButton>(radioResource, ui::Alignment::LEFTCENTER);
            radio->setState(modes[index].first == options.mode ? ui::CheckWidget::CHECK : ui::CheckWidget::UNCHECK);
            labels[index] = row->create<ui::Text>(ui::Alignment::LEFTCENTER, _T(modes[index].second));
        }
        const auto selectMode = [this, radios, modes](std::size_t index) {
            options.mode = modes[index].first;
            for (std::size_t item = 0; item < radios.size(); ++item) {
                radios[item]->setState(item == index ? ui::CheckWidget::CHECK : ui::CheckWidget::UNCHECK);
            }
        };
        for (std::size_t index = 0; index < modes.size(); ++index) {
            subscribe(ui::UIEvent::OnStateChange, radios[index]->id, [selectMode, index](const auto &event) {
                if (event.payload.state == ui::CheckWidget::CHECK) {
                    selectMode(index);
                }
            });
            subscribe(
                ui::UIEvent::OnMouseDown,
                labels[index]->id,
                [selectMode, radio = radios[index], index](const auto &event) {
                    if (event.payload.button == MouseButton::left) {
                        radio->setFocus();
                        selectMode(index);
                    }
                });
            subscribe(ui::UIEvent::OnKeyDown, radios[index]->id, [selectMode, index](const auto &event) {
                constexpr auto space = static_cast<KeyCode>(57);
                if (event.payload.key == space || event.payload.key == KeyCode::enter) {
                    selectMode(index);
                }
            });
        }

        const auto delayRow = createFormRow(fieldHeight);
        delayRow->create<ui::Text>(ui::Alignment::LEFTCENTER, _T("etabli_screenshot_delay"));
        delayField = delayRow->create<ui::SpinBox>(
            std::format("width={};height={}", delayWidth, fieldHeight),
            ui::Alignment::LEFTCENTER,
            0.0f,
            static_cast<float>(maximumDelay),
            static_cast<float>(options.delay),
            1.0f);
        delayField->setSize(delayWidth, fieldHeight);
        delayRow->create<ui::Text>(ui::Alignment::LEFTCENTER, _T("etabli_screenshot_seconds"));

        if (failed) {
            content.create<ui::Text>(ui::Alignment::TOP, _T("etabli_screenshot_failed"));
        }
    }
}
