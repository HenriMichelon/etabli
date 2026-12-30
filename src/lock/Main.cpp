import std;
import etabli.lock;

int main(
    int argc,
    char **argv) {
    if (argc != 2) {
        return 1;
    }
    const std::string_view argument{argv[1]};
    int descriptor = -1;
    const auto result = std::from_chars(argument.data(), argument.data() + argument.size(), descriptor);
    if (result.ec != std::errc{} || result.ptr != argument.data() + argument.size() || descriptor < 3) {
        return 1;
    }
    return etabli::Lock{descriptor}.run();
}
