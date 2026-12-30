module;
#include <xcb/xcb.h>

module etabli.app.screenshot_shortcuts;

import std;
import etabli.ui.key_chord;
import etabli.window_event;
import etabli.window_handles;

namespace etabli {
    namespace {

        struct X11Shortcuts {
            std::unique_ptr<xcb_connection_t, decltype(&xcb_disconnect)> connection{nullptr, xcb_disconnect};
            xcb_window_t root{};

            X11Shortcuts() {
                int screen{};
                connection.reset(xcb_connect(nullptr, &screen));
                if (xcb_connection_has_error(connection.get())) {
                    connection.reset();
                    return;
                }
                auto screens = xcb_setup_roots_iterator(xcb_get_setup(connection.get()));
                while (screen-- > 0 && screens.rem) {
                    xcb_screen_next(&screens);
                }
                if (screens.rem) {
                    root = screens.data->root;
                }
            }

            xcb_keycode_t keycode(const KeyChord &chord) const {
                if (const auto code = std::get_if<KeyCode>(&chord.key)) {
                    const auto value = static_cast<unsigned>(*code);
                    return value < 248 ? value + 8 : 0;
                }
                const auto character = upperAscii(std::get<char32_t>(chord.key));
                const auto symbol = character <= 0xff ? static_cast<xcb_keysym_t>(character)
                                                      : 0x01000000u | static_cast<xcb_keysym_t>(character);
                const auto *setup = xcb_get_setup(connection.get());
                const auto count = setup->max_keycode - setup->min_keycode + 1;
                const auto cookie = xcb_get_keyboard_mapping(connection.get(), setup->min_keycode, count);
                const std::unique_ptr<xcb_get_keyboard_mapping_reply_t, decltype(&std::free)> mapping{
                    xcb_get_keyboard_mapping_reply(connection.get(), cookie, nullptr),
                    std::free};
                if (!mapping) {
                    return 0;
                }
                const auto *symbols = xcb_get_keyboard_mapping_keysyms(mapping.get());
                for (int index = 0; index < count; ++index) {
                    const auto *keys = symbols + index * mapping->keysyms_per_keycode;
                    for (int level = 0; level < mapping->keysyms_per_keycode; ++level) {
                        if (keys[level] == symbol ||
                            (character >= U'A' && character <= U'Z' && keys[level] == symbol + ('a' - 'A'))) {
                            return setup->min_keycode + index;
                        }
                    }
                }
                return 0;
            }

            void update(
                const std::array<
                    std::optional<KeyChord>,
                    2> &bindings) {
                if (!root) {
                    return;
                }
                xcb_ungrab_key(connection.get(), XCB_GRAB_ANY, root, XCB_MOD_MASK_ANY);
                for (const auto &chord : bindings) {
                    if (!chord) {
                        continue;
                    }
                    const auto key = keycode(*chord);
                    if (!key) {
                        continue;
                    }
                    const auto &mods = chord->modifiers;
                    const auto mask = (mods.shift ? XCB_MOD_MASK_SHIFT : 0) | (mods.ctrl ? XCB_MOD_MASK_CONTROL : 0) |
                                      (mods.alt ? XCB_MOD_MASK_1 : 0) | (mods.super ? XCB_MOD_MASK_4 : 0);
                    for (const auto locks :
                         {0, int{XCB_MOD_MASK_LOCK}, int{XCB_MOD_MASK_2}, XCB_MOD_MASK_LOCK | XCB_MOD_MASK_2}) {
                        const auto cookie = xcb_grab_key_checked(
                            connection.get(),
                            false,
                            root,
                            mask | locks,
                            key,
                            XCB_GRAB_MODE_ASYNC,
                            XCB_GRAB_MODE_ASYNC);
                        std::free(xcb_request_check(connection.get(), cookie));
                    }
                }
                xcb_flush(connection.get());
            }

            bool pollEvents() {
                if (!connection) {
                    return false;
                }
                bool activated = false;
                while (auto *event = xcb_poll_for_event(connection.get())) {
                    activated |= (event->response_type & 0x7f) == XCB_KEY_PRESS;
                    std::free(event);
                }
                return activated;
            }
        };
    }

    struct ScreenshotShortcuts::Backend {
        std::array<std::string, 2> encoded;
        X11Shortcuts x11;
    };

    ScreenshotShortcuts::ScreenshotShortcuts(WindowSystem system) {
        if (system == WindowSystem::x11) {
            backend = std::make_unique<Backend>();
        }
    }
    ScreenshotShortcuts::~ScreenshotShortcuts() = default;

    bool ScreenshotShortcuts::poll(
        const std::array<
            std::optional<KeyChord>,
            2> &bindings) {
        if (!backend) {
            return false;
        }
        const std::array encoded{encodeChord(bindings[0]), encodeChord(bindings[1])};
        if (encoded != backend->encoded) {
            backend->encoded = encoded;
            backend->x11.update(bindings);
        }
        return backend->x11.pollEvents();
    }

}
