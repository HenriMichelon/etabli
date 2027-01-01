export module etabli.app.global_shortcuts;

import std;
import etabli.ui.key_chord;
import etabli.window_handles;

export namespace etabli {
    class GlobalShortcuts {
    public:
        GlobalShortcuts(
            WindowSystem system,
            bool desktopSession);
        ~GlobalShortcuts();

        static constexpr std::size_t desktopSlot = 2;
#ifdef _WIN32
        static constexpr std::size_t firstWindowSlot = desktopSlot + 1;
        using Bindings = std::array<std::optional<KeyChord>, firstWindowSlot + 5>;
#else
        using Bindings = std::array<std::optional<KeyChord>, desktopSlot + 1>;
#endif
        using Activations = std::bitset<Bindings{}.size()>;

        Activations poll(const Bindings &bindings);
        void showDesktop(WindowHandles target);

    private:
        struct Backend;
        std::unique_ptr<Backend> backend;
    };

}
