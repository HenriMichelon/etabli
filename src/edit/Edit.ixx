export module etabli.edit;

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

        int run() { return mainLoop.run(window.getNativeWindow()); }

    private:
        MainLoop mainLoop;
        EditWindow window;
    };
}
