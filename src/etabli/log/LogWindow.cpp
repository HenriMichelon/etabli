module etabli.app.log_window;

import std;
import etabli.app.theme;
import etabli.app.window_state_store;
import etabli.geometry_2d;
import etabli.locale;
import etabli.log;
import etabli.main_loop;
import etabli.syntax;
import etabli.syntax_log;
import etabli.ui.alignment;
import etabli.ui.core;
import etabli.ui.floating_window;
import etabli.ui.panel;
import etabli.ui.rich_text_area;
import etabli.ui.scroll_bar;
import etabli.ui.theme_document;
import etabli.ui.value_select;

namespace etabli {
    LogWindow::LogWindow(
        Rect workspace,
        Rect rect,
        const theme::Theme &appearance,
        std::optional<float> initialScroll)
        : FloatingWindow{
              ui::FloatingWindowConfiguration{
                  .title = _T("etabli_log"),
                  .initialRect = rect,
                  .workspace = workspace,
                  .minimumWidth = appearance.getLayout().categoryMinimumSize.width,
                  .minimumHeight = appearance.getLayout().categoryMinimumSize.height,
              },
              appearance.createWorkbenchWindowStyle()},
          appearance{appearance},
          initialScroll{initialScroll} {}

    void LogWindow::onAttach() {
        FloatingWindow::onAttach();
        view = getContent().create<ui::RichTextArea>(ui::Alignment::FILL);
        view->useExternalScrollBar(getScrollBar());
        view->setColorConverter([](const Color &color) { return ui::ThemeDocument::srgbToLinear(color); });
        refreshLog();
        if (initialScroll) {
            getScrollBar()->setValue(*initialScroll);
            initialScroll.reset();
        }
        subscribe(MainLoop::PROCESS, [this](const auto &) { refreshLog(); });
    }

    bool LogWindow::isAtBottom() const {
        const auto &bar = getScrollBar();
        return !bar || bar->getValue() >= bar->getMax();
    }

    WindowState LogWindow::getState() const {
        const auto &bar = getScrollBar();
        return {
            .rect = getRect(),
            .selection = isAtBottom() ? "" : "positioned",
            .scrollPosition = bar ? bar->getValue() : 0.0f,
        };
    }

    void LogWindow::refreshLog() {
        const auto now = std::chrono::steady_clock::now();
        if (now < nextRefresh) {
            return;
        }
        nextRefresh = now + std::chrono::milliseconds{250};
        const auto lines = Log::readHistory(historyRevision);
        if (!lines) {
            return;
        }

        const auto follow = isAtBottom();
        const LogSyntaxHighlighter highlighter;
        std::vector<Token> tokens;
        std::string markup;
        for (const auto &line : *lines) {
            tokens.clear();
            highlighter.tokenize(line, SyntaxHighlighter::STATE_NONE, tokens);
            const std::string_view text{line};
            std::size_t position{};
            for (const auto &token : tokens) {
                ui::RichTextArea::appendLiteral(markup, text.substr(position, token.start - position));
                const auto color = appearance.getLogTokenColor(token.type);
                if (!color.empty()) {
                    markup += std::format("[color={}]", color);
                }
                ui::RichTextArea::appendLiteral(markup, text.substr(token.start, token.length));
                if (!color.empty()) {
                    markup += "[/color]";
                }
                position = token.start + token.length;
            }
            ui::RichTextArea::appendLiteral(markup, text.substr(position));
            markup += '\n';
        }
        view->setText(markup);
        if (follow) {
            view->scrollToBottom();
        }
    }
}
