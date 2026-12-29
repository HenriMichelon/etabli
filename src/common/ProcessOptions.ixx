export module etabli.process_options;

import std;

export namespace etabli {
    using ProcessEnvironment = std::map<std::string, std::string>;

    std::string processCommandLine(const std::vector<std::string> &arguments);

#ifdef _WIN32
    std::wstring windowsEnvironmentBlock(const ProcessEnvironment &environment);
#endif
}
