export module etabli.edit.rest.client;

import std;
import etabli.edit.rest.request;

export namespace etabli::edit {
    struct HttpResponse {
        long status{};
        std::chrono::milliseconds duration{};
        std::string headers;
        std::string body;
        std::string error;
    };

    HttpResponse sendHttpRequest(
        const HttpRequest &request,
        std::stop_token stop);
}
