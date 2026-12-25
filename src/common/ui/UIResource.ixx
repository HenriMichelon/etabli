export module etabli.ui.uiresource;

import std;

export namespace etabli::ui {

    /**
     *Base class for style resources descriptions.
     */
    class UIResource {
    public:
        UIResource(const std::string &res) : res{res} {}

        virtual ~UIResource() = default;

        const std::string &getResource() const { return res; }

    private:
        std::string res;
    };

}