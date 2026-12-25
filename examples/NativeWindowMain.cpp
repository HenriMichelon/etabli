import std;
import etabli.native_window;

int main(
    int argc,
    char **argv) try {
    auto system = etabli::WindowSystem::automatic;
    if (argc > 1) {
        const std::string_view name = argv[1];
        if (name == "x11") {
            system = etabli::WindowSystem::x11;
        } else if (name == "wayland") {
            system = etabli::WindowSystem::wayland;
        } else if (name == "win32") {
            system = etabli::WindowSystem::win32;
        } else {
            std::cerr << "Usage: etabli_native_window [x11|wayland|win32]\n";
            return 2;
        }
    }

    etabli::NativeWindow window("Etabli", 800, 600, system, false);
    for (;;) {
        const auto event = window.waitEvent();
        if (event.type == etabli::NativeWindowEvent::Type::closeRequested) {
            return 0;
        }
        if (event.type == etabli::NativeWindowEvent::Type::resized) {
            std::cout << event.width << " x " << event.height << std::endl;
        }
    }
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
