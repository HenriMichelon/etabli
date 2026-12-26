module;
#include <xcb/xcb.h>
#include <xkbcommon/xkbcommon-keysyms.h>
#include <xkbcommon/xkbcommon.h>

export module etabli.platform.x11;

import std;
import etabli.window_backend;
import etabli.window_handles;

export namespace etabli {
    class X11Window final : public WindowBackend {
    public:
        X11Window(
            const std::string &title,
            int width,
            int height,
            bool maximized = false) {
            int screenIndex = 0;
            connection.reset(xcb_connect(nullptr, &screenIndex));
            if (!connection || xcb_connection_has_error(connection.get())) {
                throw std::runtime_error("Cannot connect to X11");
            }
            auto screen = xcb_setup_roots_iterator(xcb_get_setup(connection.get()));
            for (int index = 0; index < screenIndex && screen.rem; ++index) {
                xcb_screen_next(&screen);
            }
            if (!screen.rem) {
                throw std::runtime_error("Cannot find the X11 screen");
            }

            window = xcb_generate_id(connection.get());
            constexpr auto eventMask = XCB_EVENT_MASK_STRUCTURE_NOTIFY | XCB_EVENT_MASK_KEY_PRESS |
                                       XCB_EVENT_MASK_KEY_RELEASE | XCB_EVENT_MASK_BUTTON_PRESS |
                                       XCB_EVENT_MASK_BUTTON_RELEASE | XCB_EVENT_MASK_POINTER_MOTION;
            const std::uint32_t values[] = {screen.data->black_pixel, eventMask};
            check(xcb_create_window_checked(
                connection.get(),
                XCB_COPY_FROM_PARENT,
                window,
                screen.data->root,
                0,
                0,
                width,
                height,
                0,
                XCB_WINDOW_CLASS_INPUT_OUTPUT,
                XCB_COPY_FROM_PARENT,
                XCB_CW_BACK_PIXEL | XCB_CW_EVENT_MASK,
                values));
            protocols = atom("WM_PROTOCOLS");
            deleteWindow = atom("WM_DELETE_WINDOW");
            check(xcb_change_property_checked(
                connection.get(),
                XCB_PROP_MODE_REPLACE,
                window,
                protocols,
                XCB_ATOM_ATOM,
                32,
                1,
                &deleteWindow));
            check(xcb_change_property_checked(
                connection.get(),
                XCB_PROP_MODE_REPLACE,
                window,
                XCB_ATOM_WM_NAME,
                XCB_ATOM_STRING,
                8,
                title.size(),
                title.data()));
            check(xcb_change_property_checked(
                connection.get(),
                XCB_PROP_MODE_REPLACE,
                window,
                atom("_NET_WM_NAME"),
                atom("UTF8_STRING"),
                8,
                title.size(),
                title.data()));
            if (maximized) {
                const xcb_atom_t states[]{atom("_NET_WM_STATE_MAXIMIZED_VERT"), atom("_NET_WM_STATE_MAXIMIZED_HORZ")};
                check(xcb_change_property_checked(
                    connection.get(),
                    XCB_PROP_MODE_REPLACE,
                    window,
                    atom("_NET_WM_STATE"),
                    XCB_ATOM_ATOM,
                    32,
                    std::size(states),
                    states));
            }
            check(xcb_map_window_checked(connection.get(), window));
            updateModifierMasks();
            this->width = width;
            this->height = height;
        }

        std::optional<WindowSize> getConfiguredSize() const override {
            const auto request = xcb_get_geometry(connection.get(), window);
            const std::unique_ptr<xcb_get_geometry_reply_t, decltype(&std::free)> geometry{
                xcb_get_geometry_reply(connection.get(), request, nullptr),
                std::free};
            if (!geometry) return std::nullopt;
            return WindowSize{geometry->width, geometry->height};
        }

        std::optional<NativeWindowEvent> nextEvent(bool wait) override {
            if (auto pending = takeEvent()) return pending;
            while (true) {
                std::unique_ptr<xcb_generic_event_t, decltype(&std::free)> event(
                    wait ? xcb_wait_for_event(connection.get()) : xcb_poll_for_event(connection.get()),
                    std::free);
                if (!event) {
                    if (wait || xcb_connection_has_error(connection.get())) {
                        throw std::runtime_error("X11 connection lost");
                    }
                    return std::nullopt;
                }
                const auto type = event->response_type & 0x7f;
                switch (type) {
                case XCB_MAPPING_NOTIFY:
                    updateModifierMasks();
                    break;
                case XCB_KEY_PRESS:
                case XCB_KEY_RELEASE: {
                    xcb_key_press_event_t key;
                    std::memcpy(&key, event.get(), sizeof key);
                    const Key input{
                        static_cast<KeyCode>(key.detail >= 8 ? key.detail - 8 : 0),
                        modifiers(key.state),
                        keySymbol(key.detail, key.state)};
                    if (type == XCB_KEY_PRESS && (!input.modifiers.ctrl || input.modifiers.alt) &&
                        !input.modifiers.super) {
                        queueTextInput(input.symbol);
                    }
                    return NativeWindowEvent{
                        .type = type == XCB_KEY_PRESS ? Type::keyPressed : Type::keyReleased,
                        .key = input};
                }
                case XCB_MOTION_NOTIFY: {
                    xcb_motion_notify_event_t motion;
                    std::memcpy(&motion, event.get(), sizeof motion);
                    return NativeWindowEvent{
                        .type = Type::mouseMoved,
                        .mouse = {double(motion.event_x), double(motion.event_y), modifiers(motion.state)}};
                }
                case XCB_BUTTON_PRESS:
                case XCB_BUTTON_RELEASE: {
                    xcb_button_press_event_t button;
                    std::memcpy(&button, event.get(), sizeof button);
                    if (auto input = buttonEvent(button, type == XCB_BUTTON_PRESS)) {
                        return input;
                    }
                    break;
                }
                case XCB_CLIENT_MESSAGE: {
                    xcb_client_message_event_t message;
                    std::memcpy(&message, event.get(), sizeof message);
                    if (message.window == window && message.format == 32 && message.type == protocols &&
                        message.data.data32[0] == deleteWindow) {
                        return NativeWindowEvent{NativeWindowEvent::Type::closeRequested};
                    }
                    break;
                }
                case XCB_DESTROY_NOTIFY:
                    return NativeWindowEvent{NativeWindowEvent::Type::closeRequested};
                case XCB_CONFIGURE_NOTIFY: {
                    xcb_configure_notify_event_t size;
                    std::memcpy(&size, event.get(), sizeof size);
                    if (size.width != width || size.height != height) {
                        width = size.width;
                        height = size.height;
                        return NativeWindowEvent{NativeWindowEvent::Type::resized, width, height};
                    }
                    break;
                }
                }
            }
        }

        WindowHandles handles() const override { return {WindowSystem::x11, connection.get(), nullptr, window}; }

        void setMouseCursor(MouseCursor cursor) override {
            const auto source = xcb_generate_id(connection.get());
            constexpr char font[] = "cursor";
            check(xcb_open_font_checked(connection.get(), source, sizeof(font) - 1, font));
            const auto id = xcb_generate_id(connection.get());
            std::uint16_t glyph = 68;
            switch (cursor) {
            case MouseCursor::resizeHorizontal:
                glyph = 108;
                break;
            case MouseCursor::resizeVertical:
                glyph = 116;
                break;
            case MouseCursor::arrow:
                break;
            }
            const auto create = xcb_create_glyph_cursor_checked(
                connection.get(),
                id,
                source,
                source,
                glyph,
                glyph + 1,
                0,
                0,
                0,
                65535,
                65535,
                65535);
            xcb_close_font(connection.get(), source);
            check(create);
            const auto change = xcb_change_window_attributes_checked(connection.get(), window, XCB_CW_CURSOR, &id);
            xcb_free_cursor(connection.get(), id);
            check(change);
        }

    private:
        std::unique_ptr<xcb_connection_t, decltype(&xcb_disconnect)> connection{nullptr, xcb_disconnect};
        std::uint32_t window = 0;
        std::uint32_t protocols = 0;
        std::uint32_t deleteWindow = 0;
        int width = 0;
        int height = 0;
        std::unique_ptr<xcb_get_keyboard_mapping_reply_t, decltype(&std::free)> keyboardMapping{nullptr, std::free};
        unsigned int altMask = 0;
        unsigned int superMask = 0;
        unsigned int capsLockMask = 0;
        unsigned int numLockMask = 0;

        using Type = NativeWindowEvent::Type;

        void updateModifierMasks() {
            const auto *setup = xcb_get_setup(connection.get());
            const auto first = setup->min_keycode;
            const auto count = setup->max_keycode - first + 1;
            const auto modifierCookie = xcb_get_modifier_mapping(connection.get());
            const auto keyCookie = xcb_get_keyboard_mapping(connection.get(), first, count);
            const std::unique_ptr<xcb_get_modifier_mapping_reply_t, decltype(&std::free)> mapping{
                xcb_get_modifier_mapping_reply(connection.get(), modifierCookie, nullptr),
                std::free};
            std::unique_ptr<xcb_get_keyboard_mapping_reply_t, decltype(&std::free)> keys{
                xcb_get_keyboard_mapping_reply(connection.get(), keyCookie, nullptr),
                std::free};
            if (!mapping || !keys) {
                return;
            }

            altMask = superMask = capsLockMask = numLockMask = 0;
            const auto *keycodes = xcb_get_modifier_mapping_keycodes(mapping.get());
            const auto *symbols = xcb_get_keyboard_mapping_keysyms(keys.get());
            for (unsigned int modifier = 0; modifier < 8; ++modifier) {
                const auto mask = 1u << modifier;
                for (unsigned int index = 0; index < mapping->keycodes_per_modifier; ++index) {
                    const auto code = keycodes[modifier * mapping->keycodes_per_modifier + index];
                    if (code < first || code >= first + count) {
                        continue;
                    }
                    for (unsigned int level = 0; level < keys->keysyms_per_keycode; ++level) {
                        switch (symbols[(code - first) * keys->keysyms_per_keycode + level]) {
                        case XKB_KEY_Alt_L:
                        case XKB_KEY_Alt_R:
                            altMask |= mask;
                            break;
                        case XKB_KEY_Super_L:
                        case XKB_KEY_Super_R:
                            superMask |= mask;
                            break;
                        case XKB_KEY_Caps_Lock:
                            capsLockMask |= mask;
                            break;
                        case XKB_KEY_Num_Lock:
                            numLockMask |= mask;
                            break;
                        }
                    }
                }
            }
            keyboardMapping = std::move(keys);
        }

        char32_t keySymbol(
            unsigned int keycode,
            unsigned int state) const {
            const auto *setup = xcb_get_setup(connection.get());
            if (!keyboardMapping || keycode < setup->min_keycode || keycode > setup->max_keycode) {
                return 0;
            }
            const auto levels = keyboardMapping->keysyms_per_keycode;
            const auto *symbols = xcb_get_keyboard_mapping_keysyms(keyboardMapping.get()) +
                                  (keycode - setup->min_keycode) * levels;
            const auto group = (state >> 13) & 3u;
            const auto level = group * 2;
            if (level < levels && symbols[level] != XKB_KEY_NoSymbol) {
                return xkb_keysym_to_utf32(symbols[level]);
            }
            return levels ? xkb_keysym_to_utf32(symbols[0]) : 0;
        }

        KeyModifiers modifiers(unsigned int state) const {
            return {
                (state & XCB_MOD_MASK_CONTROL) != 0,
                (state & XCB_MOD_MASK_SHIFT) != 0,
                (state & altMask) != 0,
                (state & superMask) != 0,
                (state & capsLockMask) != 0,
                (state & numLockMask) != 0};
        }

        std::optional<NativeWindowEvent> buttonEvent(
            const xcb_button_press_event_t &button,
            bool pressed) const {
            Mouse mouse{double(button.event_x), double(button.event_y), modifiers(button.state)};
            if (button.detail >= 4 && button.detail <= 7) {
                if (!pressed) {
                    return std::nullopt;
                }
                switch (button.detail) {
                case 4:
                    mouse.scrollY = -1;
                    break;
                case 5:
                    mouse.scrollY = 1;
                    break;
                case 6:
                    mouse.scrollX = -1;
                    break;
                case 7:
                    mouse.scrollX = 1;
                    break;
                }
                return NativeWindowEvent{.type = Type::mouseScrolled, .mouse = mouse};
            }
            switch (button.detail) {
            case 1:
                mouse.button = MouseButton::left;
                break;
            case 2:
                mouse.button = MouseButton::middle;
                break;
            case 3:
                mouse.button = MouseButton::right;
                break;
            case 8:
                mouse.button = MouseButton::back;
                break;
            case 9:
                mouse.button = MouseButton::forward;
                break;
            }
            return NativeWindowEvent{
                .type = pressed ? Type::mouseButtonPressed : Type::mouseButtonReleased,
                .mouse = mouse};
        }

        void check(xcb_void_cookie_t cookie) {
            if (auto *error = xcb_request_check(connection.get(), cookie)) {
                std::free(error);
                throw std::runtime_error("X11 rejected a window request");
            }
        }

        std::uint32_t atom(std::string_view name) {
            auto *reply = xcb_intern_atom_reply(
                connection.get(),
                xcb_intern_atom(connection.get(), 0, name.size(), name.data()),
                nullptr);
            if (!reply) {
                throw std::runtime_error("Cannot create X11 window atom");
            }
            const auto value = reply->atom;
            std::free(reply);
            return value;
        }
    };
}
