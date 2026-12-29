export module etabli.tool_launcher;

import std;

export namespace etabli {
    void launchTool(
        const std::filesystem::path &executable,
        std::span<const std::filesystem::path::string_type> arguments = {});
}
