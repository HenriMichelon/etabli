module etabli.screenshot.window;

import std;
import etabli.screenshot.capture;
import etabli.context;
import etabli.event_manager;
import etabli.geometry_2d;
import etabli.ui.floating_window;
import etabli.locale;
import etabli.resources.image;
import etabli.resources.image_manager;
import etabli.resources.unique;
import etabli.ui.alignment;
import etabli.ui.button;
import etabli.ui.core;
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

namespace etabli {
    namespace {
        constexpr float contentPadding = 32.0f;
        constexpr float fieldHeight = 56.0f;
        constexpr float actionHeight = 66.0f;
        constexpr float buttonWidth = 228.0f;
        constexpr float delayWidth = 130.0f;
        constexpr int maximumDelay = 60;
    }

    ScreenshotWindow::ScreenshotWindow(
        ScreenshotOptions options,
        std::filesystem::path image,
        bool failed)
        : ui::FloatingWindow{
              ui::FloatingWindowConfiguration{
                  .title = _T("etabli_screenshot"),
                  .initialRect =
                      Rect{
                          0,
                          0,
                          600,
                          450},
                  .workspace =
                      Rect{
                          0,
                          0,
                          600,
                          450}},
              {}},
          options{options},
          image{std::move(image)},
          failed{failed} {
        useNativeFrame();
    }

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
        ui::FloatingWindow::onAttach();
        auto &content = getContent();
        content.setPadding(contentPadding);
        const auto field = std::format("height={}", fieldHeight);
        const auto actions = content.create<ui::Panel>(std::format("height={}", actionHeight), ui::Alignment::BOTTOM);
        actions->setDrawBackground(false);
        const auto addButton = [this, &actions](const char *label, auto action) {
            const auto button = actions->create<ui::Button>(std::format("width={}", buttonWidth), ui::Alignment::RIGHT);
            button->create<ui::Text>(ui::Alignment::CENTER, _T(label));
            subscribe(ui::UIEvent::OnClick, button->id, [action](const auto &) { action(); });
        };

        if (!image.empty()) {
            const auto status = content.create<ui::Text>(ui::Alignment::BOTTOM);
            addButton("etabli_screenshot_save", [this, status] {
                auto destination = chooseScreenshotDestination(image.filename());
                if (destination.empty()) {
                    return;
                }
                std::error_code error;
                std::filesystem::copy_file(
                    image,
                    destination,
                    std::filesystem::copy_options::overwrite_existing,
                    error);
                status->setText(_T(error ? "etabli_screenshot_save_failed" : "etabli_screenshot_saved"));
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
        addButton("etabli_screenshot_cancel", [this] { requestClose(); });

        content.create<ui::Text>(ui::Alignment::TOP, _T("etabli_screenshot_mode"));
        constexpr std::array modes{
            std::pair{ScreenshotMode::SCREEN, "etabli_screenshot_screen"},
            std::pair{ScreenshotMode::WINDOW, "etabli_screenshot_window"},
            std::pair{ScreenshotMode::RECTANGLE, "etabli_screenshot_rectangle"}};
        std::array<std::shared_ptr<ui::RadioButton>, modes.size()> radios;
        std::array<std::shared_ptr<ui::Text>, modes.size()> labels;
        for (std::size_t index = 0; index < modes.size(); ++index) {
            const auto row = content.create<ui::Panel>(field, ui::Alignment::TOP);
            row->setDrawBackground(false);
            auto &radio = radios[index];
            radio = row->create<ui::RadioButton>("height=28", ui::Alignment::LEFTCENTER);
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

        const auto delayRow = content.create<ui::Panel>(field, ui::Alignment::TOP);
        delayRow->setDrawBackground(false);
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
