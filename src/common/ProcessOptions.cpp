module;
#ifdef _WIN32
#include <windows.h>
#endif

module etabli.process_options;

import std;

namespace etabli {
    std::string processCommandLine(const std::vector<std::string> &arguments) {
        auto command = std::ostringstream{};
        for (const auto &argument : arguments) {
            if (command.tellp() > 0) {
                command << ' ';
            }
#ifdef _WIN32
            command << '"';
            auto backslashes = std::size_t{};
            for (const auto character : argument) {
                if (character == '\\') {
                    ++backslashes;
                } else {
                    command << std::string(backslashes * (character == '"' ? 2 : 1), '\\');
                    if (character == '"') {
                        command << '\\';
                    }
                    command << character;
                    backslashes = 0;
                }
            }
            command << std::string(backslashes * 2, '\\') << '"';
#else
            command << std::quoted(argument);
#endif
        }
        return command.str();
    }

#ifdef _WIN32
    std::wstring windowsEnvironmentBlock(const ProcessEnvironment &environment) {
        if (environment.empty()) {
            return {};
        }
        const auto freeEnvironment = [](wchar_t *block) { FreeEnvironmentStringsW(block); };
        const auto inherited = std::unique_ptr<wchar_t, decltype(freeEnvironment)>{
            GetEnvironmentStringsW(),
            freeEnvironment};
        if (!inherited) {
            throw std::runtime_error("Could not read the process environment");
        }
        const auto less = [](const std::wstring &left, const std::wstring &right) {
            return CompareStringOrdinal(left.c_str(), -1, right.c_str(), -1, TRUE) == CSTR_LESS_THAN;
        };
        auto values = std::map<std::wstring, std::wstring, decltype(less)>{less};
        for (auto entry = inherited.get(); *entry;) {
            const auto setting = std::wstring{entry};
            const auto separator = setting.find(L'=', 1);
            if (separator != std::wstring::npos) {
                values.emplace(setting.substr(0, separator), setting.substr(separator + 1));
            }
            entry += setting.size() + 1;
        }
        const auto wide = [](const std::string &text) {
            return std::filesystem::path{std::u8string{text.begin(), text.end()}}.native();
        };
        for (const auto &[name, value] : environment) {
            values.insert_or_assign(wide(name), wide(value));
        }
        auto block = std::wstring{};
        for (const auto &[name, value] : values) {
            block += name + L'=' + value;
            block += L'\0';
        }
        block += L'\0';
        return block;
    }
#endif
}
