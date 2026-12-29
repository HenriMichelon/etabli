export module etabli.workbench.window;

import etabli.native_window;

export namespace etabli::workbench {
    class WorkbenchWindow {
    public:
        WorkbenchWindow(const NativeWindowConfiguration &configuration);

        NativeWindow &getNativeWindow() { return window; }

    private:
        NativeWindow window;
    };
}
