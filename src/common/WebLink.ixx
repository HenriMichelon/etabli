export module etabli.web_link;

import std;

export namespace etabli {
    struct WebLink {
        std::string url;
        std::string title;
    };

    using WebLinkDropHandler = std::function<bool(const WebLink *, double, double)>;

    bool isWebUrl(std::string_view url);
    std::optional<WebLink> parseWebLink(
        std::string_view text,
        bool titled = false);
    std::optional<WebLink> parseMozillaWebLink(std::string_view text);
}
