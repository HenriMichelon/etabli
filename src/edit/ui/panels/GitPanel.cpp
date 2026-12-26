module etabli.edit.ui.panel.git;

import etabli.locale;
import etabli.ui.alignment;

namespace etabli::edit {
    void GitPanel::eventAttach() {
        Widget::eventAttach();
        heading = create<ui::Text>(ui::Alignment::TOP, _T("git_loading"));
        changes = create<ui::TreeView>(ui::Alignment::FILL);
    }

    void GitPanel::reload(const std::filesystem::path &root) {
        directory = root;
#if defined(__linux__) || defined(_WIN32)
        if (process) {
            reloadPending = true;
            return;
        }
        if (root.empty()) {
            changes->removeAllItems();
            heading->setText(_T("git_no_folder"));
            return;
        }
        try {
            process = std::make_unique<ProcessRunner>(
                "git --no-optional-locks status --porcelain=v1 --branch --untracked-files=all",
                root,
                [this](const ProcessStreamType stream, const std::string &line) {
                    std::lock_guard lock{mutex};
                    if (stream == ProcessStreamType::STDOUT) {
                        status.lines.push_back(line);
                    } else {
                        status.error = line;
                    }
                },
                [this](const int code) {
                    std::lock_guard lock{mutex};
                    status.exitCode = code;
                });
        } catch (const std::exception &) {
            changes->removeAllItems();
            heading->setText(_T("git_unavailable"));
        }
#else
        heading->setText(_T("git_unavailable"));
#endif
    }

    void GitPanel::updateStatus() {
#if defined(__linux__) || defined(_WIN32)
        GitStatus result;
        {
            std::lock_guard lock{mutex};
            if (!status.exitCode) {
                return;
            }
            result = std::exchange(status, {});
        }
        process.reset();
        if (std::exchange(reloadPending, false)) {
            reload(directory);
            return;
        }
        showStatus(result);
#endif
    }

    void GitPanel::showStatus(const GitStatus &result) {
        if (result.exitCode != 0) {
            changes->removeAllItems();
            heading->setText(result.error.empty() ? _T("git_unavailable") : result.error);
            return;
        }
        changes->updateItems([&] {
            changes->removeAllItems();
            for (const auto &line : result.lines) {
                if (line.starts_with("## ")) {
                    heading->setText(line.substr(3));
                } else {
                    changes->addItem(std::make_shared<ui::Text>(line));
                }
            }
            if (changes->getItems().empty()) {
                changes->addItem(std::make_shared<ui::Text>(_T("git_clean")));
            }
        });
    }
}
