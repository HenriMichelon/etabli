export module etabli.edit.ui.panel.git;

import std;
import etabli.process_runner;
import etabli.ui.core;
import etabli.ui.text;
import etabli.ui.tree_view;

export namespace etabli::edit {
    struct GitStatus {
        std::vector<std::string> lines;
        std::string error;
        std::optional<int> exitCode;
    };

    class GitPanel : public ui::Widget {
    public:
        void eventAttach() override;
        void reload(const std::filesystem::path &root);
        void updateStatus();

    private:
        std::filesystem::path directory;
        std::shared_ptr<ui::Text> heading;
        std::shared_ptr<ui::TreeView> changes;
        std::mutex mutex;
        GitStatus status;
        bool reloadPending{false};
#if defined(__linux__) || defined(_WIN32)
        std::unique_ptr<ProcessRunner> process;
#endif

        void showStatus(const GitStatus &result);
    };
}
