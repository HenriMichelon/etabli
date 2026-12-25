import std;
import etabli.edit;

int etabliMain() try {
    etabli::edit::Edit edit;
    return edit.run();
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
