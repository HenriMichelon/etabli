export module etabli.locale;

import std;

export namespace etabli {
    class Locale {
    public:
        static const std::string &getLocale() { return current; }
        static void setLocale(std::string locale) { current = std::move(locale); }

    private:
        inline static std::string current;
    };
}
