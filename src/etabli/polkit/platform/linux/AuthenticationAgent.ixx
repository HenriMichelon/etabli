export module etabli.app.authentication_agent;

import std;

export namespace etabli {
    struct AuthenticationRequest {
        enum class Stage { CHOOSE, WAITING, PROMPT, FAILED };

        unsigned long id{};
        unsigned long revision{};
        std::string message;
        std::vector<std::string> identities;
        std::string prompt;
        std::string status;
        Stage stage{Stage::CHOOSE};
        bool echo{};
    };

    class AuthenticationAgent {
    public:
        AuthenticationAgent();
        ~AuthenticationAgent();

        void poll();
        const AuthenticationRequest *getRequest() const;
        void selectIdentity(
            unsigned long id,
            std::size_t index);
        void respond(
            unsigned long id,
            unsigned long revision,
            const char *response);
        void cancel(unsigned long id);

    private:
        struct Impl;
        std::unique_ptr<Impl> impl;
    };
}
