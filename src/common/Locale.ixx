export module etabli.locale;

import std;

export namespace etabli {
    class Locale {
    public:
        struct Translate {
            std::string operator()(const std::string &key) const;
        };

        static void load(const std::string &file = "default");
        static void setLocale(const std::string &lang);
        static const std::string &getLocale() { return currentLocale; }

    private:
        static std::string currentLocale;
        static std::vector<std::string> loadedFileNames;
        static std::map<std::string, std::set<std::string>> loadedFilesByLocale;
        static std::map<std::string, std::map<std::string, std::string>> translations;
    };

    inline constexpr Locale::Translate _T{};
}
