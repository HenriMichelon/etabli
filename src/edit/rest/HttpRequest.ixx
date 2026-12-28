export module etabli.edit.rest.request;

import std;

export namespace etabli::edit {
    struct HttpRequest {
        std::size_t line{};
        std::size_t firstLine{};
        std::string name;
        std::string method;
        std::string url;
        std::vector<std::string> headers;
        std::string body;
    };

    using HttpVariables = std::map<std::string, std::string>;

    struct HttpDocument {
        HttpVariables variables;
        std::vector<HttpRequest> requests;
    };

    HttpDocument parseHttpDocument(std::string_view text);
    HttpRequest resolveHttpRequest(
        HttpRequest request,
        const HttpVariables &variables,
        const HttpVariables &localVariables,
        const HttpVariables &responses);
}
