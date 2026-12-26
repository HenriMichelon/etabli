export module etabli.edit.sources.git_line_diff;

import std;

export namespace etabli::edit {
    enum class GitLineChange { NONE, ADDED, MODIFIED, DELETED, UNTRACKED };

    std::vector<GitLineChange> gitLineChanges(std::string_view diff,
                                              std::size_t lineCount);
}
