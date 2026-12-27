export module etabli.edit;

import std;
import etabli.edit.window;
import etabli.main_loop;
import etabli.native_window;

export namespace etabli::edit {
    class Edit {
    public:
        Edit(const NativeWindowConfiguration &configuration)
            : window{
                  configuration,
                  [this] { mainLoop.requestQuit(); }} {}

        int run(const std::function<bool()> &isInterrupted = {}) {
            return mainLoop.run(window.getNativeWindow(), isInterrupted);
        }

    private:
        MainLoop mainLoop;
        EditWindow window;
    };
}
