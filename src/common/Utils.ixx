export module etabli.utils;

import std;
import etabli.geometry_2d;

export namespace etabli {
    const std::filesystem::path &getResourceDirectory();

    void require(
        auto predicate,
        std::string_view message) {
        if (!predicate()) {
            throw std::logic_error(std::string{message});
        }
    }

    std::vector<std::string_view> split(
        std::string_view text,
        char delimiter) {
        std::vector<std::string_view> result;
        for (auto part : text | std::views::split(delimiter)) {
            result.emplace_back(part.begin(), part.end());
        }
        return result;
    }

    std::string to_lower(std::string_view input) {
        std::string text{input};
        std::ranges::transform(text, text.begin(), [](unsigned char ch) {
            return static_cast<char>(std::tolower(ch));
        });
        return text;
    }

    std::string to_string(const Color &color) { return std::format("{},{},{},{}", color.r, color.g, color.b, color.a); }

    std::string get_locale() {
        try {
            return std::locale{""}.name();
        } catch (const std::runtime_error &) {
            return {};
        }
    }
}
