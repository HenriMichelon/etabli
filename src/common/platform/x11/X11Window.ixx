/*
 * GNU LGPL v3 with AI Restrictions
 * Copyright (c) 2026-present, Henri Michelon
 *
 * This software is licensed under the GNU Lesser General Public
 * License version 3 (LGPL v3), with additional restrictions
 * prohibiting its use for training or improving artificial
 * intelligence and machine learning systems.
 *
 * Commercial use, modification, and redistribution are permitted,
 * subject to the terms and conditions of the license.
 *
 * This software is provided "AS IS", without warranty of any kind.
 *
 * See the LICENSE file at the root of this repository for
 * the complete license terms and conditions.
 */

module;
#include <xcb/render.h>
#include <xcb/xcb.h>
#include <xkbcommon/xkbcommon-keysyms.h>
#include <xkbcommon/xkbcommon.h>

export module etabli.platform.x11;

import std;
import etabli.resources.cursor_images;
import etabli.window_backend;
import etabli.window_event;
import etabli.window_handles;

export namespace etabli {
    class X11Window final : public WindowBackend {
    public:
        X11Window(
            const std::string &title,
            int width,
            int height,
            bool maximized = false,
            WindowSize iconSize = {},
            std::span<const std::uint32_t> iconPixels = {},
            const std::string &appId = {},
            bool fullscreen = false) {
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
                                       XCB_EVENT_MASK_BUTTON_RELEASE | XCB_EVENT_MASK_POINTER_MOTION |
                                       XCB_EVENT_MASK_PROPERTY_CHANGE;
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
            clipboard = atom("CLIPBOARD");
            targets = atom("TARGETS");
            utf8String = atom("UTF8_STRING");
            plainText = atom("text/plain;charset=utf-8");
            incremental = atom("INCR");
            clipboardProperty = atom("ETABLI_CLIPBOARD");
            plainTextFallback = atom("text/plain");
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
            setTitle(title);
            if (!appId.empty()) {
                auto windowClass = appId;
                windowClass.push_back('\0');
                windowClass += appId;
                windowClass.push_back('\0');
                check(xcb_change_property_checked(
                    connection.get(),
                    XCB_PROP_MODE_REPLACE,
                    window,
                    XCB_ATOM_WM_CLASS,
                    XCB_ATOM_STRING,
                    8,
                    static_cast<std::uint32_t>(windowClass.size()),
                    windowClass.data()));
            }
            if (!iconPixels.empty()) {
                setWindowIcon(iconSize, iconPixels);
            }
            if (fullscreen || maximized) {
                std::vector<xcb_atom_t> states;
                if (fullscreen) {
                    states.push_back(atom("_NET_WM_STATE_FULLSCREEN"));
                } else {
                    states = {atom("_NET_WM_STATE_MAXIMIZED_VERT"), atom("_NET_WM_STATE_MAXIMIZED_HORZ")};
                }
                check(xcb_change_property_checked(
                    connection.get(),
                    XCB_PROP_MODE_REPLACE,
                    window,
                    atom("_NET_WM_STATE"),
                    XCB_ATOM_ATOM,
                    32,
                    static_cast<std::uint32_t>(states.size()),
                    states.data()));
            }
            setMouseCursor(MouseCursor::arrow);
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
                    lastInputTimestamp = key.time;
                    Key input{
                        static_cast<KeyCode>(key.detail >= 8 ? key.detail - 8 : 0),
                        modifiers(key.state),
                        keySymbol(key.detail, key.state)};
                    if ((input.code == KeyCode::leftShift || input.code == KeyCode::rightShift) &&
                        (mouseCursor == MouseCursor::dragMove || mouseCursor == MouseCursor::dragCopy)) {
                        const auto query = xcb_query_pointer(connection.get(), key.event);
                        const std::unique_ptr<xcb_query_pointer_reply_t, decltype(&std::free)> pointer{
                            xcb_query_pointer_reply(connection.get(), query, nullptr),
                            std::free};
                        if (pointer) {
                            input.modifiers.shift = modifiers(pointer->mask).shift;
                        }
                    }
                    if (type == XCB_KEY_PRESS &&
                        (!input.modifiers.ctrl || input.modifiers.alt || (key.state & levelThreeMask)) &&
                        !input.modifiers.super) {
                        queueTextInput(keySymbol(key.detail, key.state, true));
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
                    lastInputTimestamp = button.time;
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
                case XCB_SELECTION_NOTIFY: {
                    xcb_selection_notify_event_t selection;
                    std::memcpy(&selection, event.get(), sizeof selection);
                    if (!clipboardReads.empty() && !receivingChunks && selection.requestor == window &&
                        selection.selection == clipboard && selection.target == clipboardTarget) {
                        if (selection.property == clipboardProperty) {
                            readClipboardProperty();
                        } else {
                            requestNextClipboardTarget();
                        }
                    }
                    break;
                }
                case XCB_SELECTION_REQUEST: {
                    xcb_selection_request_event_t request;
                    std::memcpy(&request, event.get(), sizeof request);
                    sendClipboard(request);
                    break;
                }
                case XCB_PROPERTY_NOTIFY: {
                    xcb_property_notify_event_t property;
                    std::memcpy(&property, event.get(), sizeof property);
                    if (property.state == XCB_PROPERTY_DELETE) {
                        sendClipboardChunk(property.window, property.atom);
                    } else if (receivingChunks && property.window == window && property.atom == clipboardProperty) {
                        readClipboardProperty();
                    }
                    break;
                }
                case XCB_DESTROY_NOTIFY: {
                    xcb_destroy_notify_event_t destroyed;
                    std::memcpy(&destroyed, event.get(), sizeof destroyed);
                    if (destroyed.window == window) {
                        return NativeWindowEvent{NativeWindowEvent::Type::closeRequested};
                    }
                    std::erase_if(clipboardTransfers, [&destroyed](const auto &entry) {
                        return entry.first.first == destroyed.window;
                    });
                    break;
                }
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

        void setTitle(const std::string &title) override {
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
        }

        std::uint32_t getLastInputTimestamp() const override { return lastInputTimestamp; }

        void requestClipboardText(std::function<void(std::string)> receive) override {
            clipboardReads.push(std::move(receive));
            if (clipboardReads.size() == 1) {
                convertClipboard(utf8String);
            }
        }

        void setClipboardText(const std::string &text) override {
            clipboardText = std::make_shared<const std::string>(text);
            xcb_set_selection_owner(connection.get(), window, clipboard, XCB_CURRENT_TIME);
            xcb_flush(connection.get());
        }

        void setMouseCursor(MouseCursor cursor) override {
            mouseCursor = cursor;
            const auto size = getLinuxCursorSize();
            auto [entry, inserted] = cursors.try_emplace({cursorSet, cursor, size}, XCB_NONE);
            if (inserted) {
                if (const auto image = getCursorImage(cursorSet, cursor, size)) {
                    entry->second = createColorCursor(*image);
                }
            }
            if (entry->second != XCB_NONE &&
                requestSucceeded(
                    xcb_change_window_attributes_checked(connection.get(), window, XCB_CW_CURSOR, &entry->second))) {
                return;
            }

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
            case MouseCursor::hand:
                glyph = 60;
                break;
            case MouseCursor::resizeDiagonalNWSE:
                glyph = 14;
                break;
            case MouseCursor::dragMove:
                glyph = 52;
                break;
            case MouseCursor::dragShortcut:
            case MouseCursor::dragCopy:
                glyph = 90;
                break;
            case MouseCursor::dragForbidden:
                glyph = 0;
                break;
            case MouseCursor::text:
                glyph = 152;
                break;
            case MouseCursor::wait:
                glyph = 150;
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
        struct ClipboardTransfer {
            std::shared_ptr<const std::string> text;
            xcb_atom_t target;
            std::size_t offset{};
        };

        static constexpr std::size_t CLIPBOARD_CHUNK_SIZE = 64 * 1024;
        xcb_timestamp_t lastInputTimestamp{};
        xcb_atom_t clipboard{};
        xcb_atom_t targets{};
        xcb_atom_t utf8String{};
        xcb_atom_t plainText{};
        xcb_atom_t incremental{};
        xcb_atom_t clipboardProperty{};
        xcb_atom_t plainTextFallback{};
        xcb_atom_t clipboardTarget{};
        bool receivingChunks = false;
        std::string receivedClipboard;
        std::queue<std::function<void(std::string)>> clipboardReads;
        std::shared_ptr<const std::string> clipboardText;
        std::map<std::pair<xcb_window_t, xcb_atom_t>, ClipboardTransfer> clipboardTransfers;
        std::unique_ptr<xcb_connection_t, decltype(&xcb_disconnect)> connection{nullptr, xcb_disconnect};
        std::map<std::tuple<std::string, MouseCursor, int>, xcb_cursor_t> cursors;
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
        unsigned int levelThreeMask = 0;

        using Type = NativeWindowEvent::Type;

        bool requestSucceeded(xcb_void_cookie_t cookie) {
            const std::unique_ptr<xcb_generic_error_t, decltype(&std::free)> error{
                xcb_request_check(connection.get(), cookie),
                std::free};
            return !error && !xcb_connection_has_error(connection.get());
        }

        xcb_cursor_t createColorCursor(const CursorImage &image) {
            auto *conn = connection.get();
            const auto *extension = xcb_get_extension_data(conn, &xcb_render_id);
            if (!extension || !extension->present) {
                return XCB_NONE;
            }
            const auto request = xcb_render_query_pict_formats(conn);
            const std::unique_ptr<xcb_render_query_pict_formats_reply_t, decltype(&std::free)> formats{
                xcb_render_query_pict_formats_reply(conn, request, nullptr),
                std::free};
            if (!formats) {
                return XCB_NONE;
            }
            xcb_render_pictformat_t format = XCB_NONE;
            for (auto it = xcb_render_query_pict_formats_formats_iterator(formats.get()); it.rem;
                 xcb_render_pictforminfo_next(&it)) {
                const auto &info = *it.data;
                const auto &direct = info.direct;
                if (info.type == XCB_RENDER_PICT_TYPE_DIRECT && info.depth == 32 && direct.alpha_shift == 24 &&
                    direct.red_shift == 16 && direct.green_shift == 8 && direct.blue_shift == 0 &&
                    direct.alpha_mask == 255 && direct.red_mask == 255 && direct.green_mask == 255 &&
                    direct.blue_mask == 255) {
                    format = info.id;
                    break;
                }
            }
            if (format == XCB_NONE) {
                return XCB_NONE;
            }

            const auto serverLittleEndian = xcb_get_setup(conn)->image_byte_order == XCB_IMAGE_ORDER_LSB_FIRST;
            const auto hostLittleEndian = std::endian::native == std::endian::little;
            auto pixels = image.pixels;
            if (serverLittleEndian != hostLittleEndian) {
                for (auto &pixel : pixels) {
                    pixel = std::byteswap(pixel);
                }
            }

            const auto pixmap = xcb_generate_id(conn);
            if (!requestSucceeded(xcb_create_pixmap_checked(conn, 32, pixmap, window, image.size, image.size))) {
                return XCB_NONE;
            }
            const auto gc = xcb_generate_id(conn);
            if (!requestSucceeded(xcb_create_gc_checked(conn, gc, pixmap, 0, nullptr))) {
                xcb_free_pixmap(conn, pixmap);
                return XCB_NONE;
            }

            bool uploaded = true;
            constexpr int rowsPerRequest = 32;
            for (int y = 0; y < image.size && uploaded; y += rowsPerRequest) {
                const int rows = std::min(rowsPerRequest, image.size - y);
                const auto *data = reinterpret_cast<const std::uint8_t *>(pixels.data() + y * image.size);
                uploaded = requestSucceeded(xcb_put_image_checked(
                    conn,
                    XCB_IMAGE_FORMAT_Z_PIXMAP,
                    pixmap,
                    gc,
                    image.size,
                    rows,
                    0,
                    y,
                    0,
                    32,
                    rows * image.size * sizeof(std::uint32_t),
                    data));
            }
            xcb_free_gc(conn, gc);
            if (!uploaded) {
                xcb_free_pixmap(conn, pixmap);
                return XCB_NONE;
            }

            const auto picture = xcb_generate_id(conn);
            const auto created = requestSucceeded(
                xcb_render_create_picture_checked(conn, picture, pixmap, format, 0, nullptr));
            xcb_free_pixmap(conn, pixmap);
            if (!created) {
                return XCB_NONE;
            }
            const auto id = xcb_generate_id(conn);
            const auto cursorCreated = requestSucceeded(
                xcb_render_create_cursor_checked(conn, id, picture, image.hotX, image.hotY));
            xcb_render_free_picture(conn, picture);
            return cursorCreated ? id : XCB_NONE;
        }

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

            altMask = superMask = capsLockMask = numLockMask = levelThreeMask = 0;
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
                        case XKB_KEY_ISO_Level3_Shift:
                        case XKB_KEY_ISO_Level3_Latch:
                        case XKB_KEY_ISO_Level3_Lock:
                        case XKB_KEY_Mode_switch:
                            levelThreeMask |= mask;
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
            unsigned int state,
            bool textInput = false) const {
            const auto *setup = xcb_get_setup(connection.get());
            if (!keyboardMapping || keycode < setup->min_keycode || keycode > setup->max_keycode) {
                return 0;
            }
            const auto levels = keyboardMapping->keysyms_per_keycode;
            const auto *symbols = xcb_get_keyboard_mapping_keysyms(keyboardMapping.get()) +
                                  (keycode - setup->min_keycode) * levels;
            const auto symbolAt = [symbols, levels](unsigned int level) {
                return level < levels ? symbols[level] : xkb_keysym_t{XKB_KEY_NoSymbol};
            };
            const auto group = (state >> 13) & 3u;
            auto level = group * 2;
            if (symbolAt(level) == XKB_KEY_NoSymbol) {
                level = 0;
            }
            if (!textInput) {
                return xkb_keysym_to_utf32(symbolAt(level));
            }

            if (state & levelThreeMask) {
                const auto alternateLevel = 4 + group * 2;
                if (symbolAt(alternateLevel) != XKB_KEY_NoSymbol) {
                    level = alternateLevel;
                } else if (group == 0 && levels <= 4 && symbolAt(2) != XKB_KEY_NoSymbol) {
                    level = 2;
                }
            }

            auto normal = symbolAt(level);
            auto shifted = symbolAt(level + 1);
            if (shifted == XKB_KEY_NoSymbol) {
                shifted = xkb_keysym_to_upper(normal);
                normal = xkb_keysym_to_lower(normal);
            }

            const auto shift = (state & XCB_MOD_MASK_SHIFT) != 0;
            const auto numericKeypad = (shifted >= XKB_KEY_KP_0 && shifted <= XKB_KEY_KP_9) ||
                                       shifted == XKB_KEY_KP_Decimal || shifted == XKB_KEY_KP_Separator;
            if (state & numLockMask && numericKeypad) {
                return xkb_keysym_to_utf32(shift ? normal : shifted);
            }
            if (state & capsLockMask && normal != shifted && xkb_keysym_to_upper(normal) == shifted) {
                return xkb_keysym_to_utf32(shift ? normal : shifted);
            }
            return xkb_keysym_to_utf32(shift ? shifted : normal);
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

        void convertClipboard(xcb_atom_t target) {
            clipboardTarget = target;
            xcb_convert_selection(connection.get(), window, clipboard, target, clipboardProperty, XCB_CURRENT_TIME);
            xcb_flush(connection.get());
        }

        void requestNextClipboardTarget() {
            if (clipboardTarget == utf8String) {
                convertClipboard(plainText);
            } else if (clipboardTarget == plainText) {
                convertClipboard(plainTextFallback);
            } else if (clipboardTarget == plainTextFallback) {
                convertClipboard(XCB_ATOM_STRING);
            } else {
                finishClipboardRead({});
            }
        }

        void readClipboardProperty() {
            const auto request = xcb_get_property(
                connection.get(),
                true,
                window,
                clipboardProperty,
                XCB_GET_PROPERTY_TYPE_ANY,
                0,
                std::numeric_limits<std::int32_t>::max() / 4);
            const std::unique_ptr<xcb_get_property_reply_t, decltype(&std::free)> reply{
                xcb_get_property_reply(connection.get(), request, nullptr),
                std::free};
            if (reply && !receivingChunks && reply->type == incremental && reply->format == 32 &&
                reply->value_len == 1 && reply->bytes_after == 0) {
                receivingChunks = true;
                return;
            }
            if (!reply || reply->type != clipboardTarget || reply->format != 8 || reply->bytes_after != 0) {
                xcb_delete_property(connection.get(), window, clipboardProperty);
                xcb_flush(connection.get());
                if (receivingChunks) {
                    finishClipboardRead({});
                } else {
                    requestNextClipboardTarget();
                }
                return;
            }

            const auto *text = static_cast<const char *>(xcb_get_property_value(reply.get()));
            if (clipboardTarget == XCB_ATOM_STRING) {
                for (const unsigned char character : std::string_view{text, reply->value_len}) {
                    if (character < 0x80) {
                        receivedClipboard.push_back(static_cast<char>(character));
                    } else {
                        receivedClipboard.push_back(static_cast<char>(0xc0 | (character >> 6)));
                        receivedClipboard.push_back(static_cast<char>(0x80 | (character & 0x3f)));
                    }
                }
            } else {
                receivedClipboard.append(text, reply->value_len);
            }
            if (!receivingChunks || reply->value_len == 0) {
                finishClipboardRead(std::exchange(receivedClipboard, {}));
            }
        }

        void finishClipboardRead(std::string text) {
            auto receive = std::move(clipboardReads.front());
            clipboardReads.pop();
            receivingChunks = false;
            receivedClipboard.clear();
            if (!clipboardReads.empty()) {
                convertClipboard(utf8String);
            }
            receive(std::move(text));
        }

        void sendClipboard(const xcb_selection_request_event_t &request) {
            const auto property = request.property == XCB_ATOM_NONE ? request.target : request.property;
            xcb_selection_notify_event_t reply{};
            reply.response_type = XCB_SELECTION_NOTIFY;
            reply.time = request.time;
            reply.requestor = request.requestor;
            reply.selection = request.selection;
            reply.target = request.target;

            if (request.owner == window && request.selection == clipboard && clipboardText) {
                if (request.target == targets) {
                    const xcb_atom_t supported[]{targets, utf8String, plainText};
                    xcb_change_property(
                        connection.get(),
                        XCB_PROP_MODE_REPLACE,
                        request.requestor,
                        property,
                        XCB_ATOM_ATOM,
                        32,
                        std::size(supported),
                        supported);
                    reply.property = property;
                } else if (request.target == utf8String || request.target == plainText) {
                    if (clipboardText->size() <= CLIPBOARD_CHUNK_SIZE) {
                        xcb_change_property(
                            connection.get(),
                            XCB_PROP_MODE_REPLACE,
                            request.requestor,
                            property,
                            request.target,
                            8,
                            clipboardText->size(),
                            clipboardText->data());
                        reply.property = property;
                    } else if (clipboardText->size() <= std::numeric_limits<std::uint32_t>::max()) {
                        constexpr std::uint32_t mask = XCB_EVENT_MASK_PROPERTY_CHANGE | XCB_EVENT_MASK_STRUCTURE_NOTIFY;
                        if (request.requestor == window || listenForClipboardTransfer(request.requestor, mask)) {
                            clipboardTransfers.insert_or_assign(
                                {request.requestor, property},
                                ClipboardTransfer{clipboardText, request.target});
                            const auto size = static_cast<std::uint32_t>(clipboardText->size());
                            xcb_change_property(
                                connection.get(),
                                XCB_PROP_MODE_REPLACE,
                                request.requestor,
                                property,
                                incremental,
                                32,
                                1,
                                &size);
                            reply.property = property;
                        }
                    }
                }
            }

            std::array<char, 32> event{};
            std::memcpy(event.data(), &reply, sizeof reply);
            xcb_send_event(connection.get(), false, request.requestor, XCB_EVENT_MASK_NO_EVENT, event.data());
            xcb_flush(connection.get());
        }

        bool listenForClipboardTransfer(
            const xcb_window_t requestor,
            const std::uint32_t mask) {
            const auto cookie = xcb_change_window_attributes_checked(
                connection.get(),
                requestor,
                XCB_CW_EVENT_MASK,
                &mask);
            const std::unique_ptr<xcb_generic_error_t, decltype(&std::free)> error{
                xcb_request_check(connection.get(), cookie),
                std::free};
            return !error;
        }

        void sendClipboardChunk(
            const xcb_window_t requestor,
            const xcb_atom_t property) {
            const auto found = clipboardTransfers.find({requestor, property});
            if (found == clipboardTransfers.end()) {
                return;
            }
            auto &transfer = found->second;
            const auto size = std::min(CLIPBOARD_CHUNK_SIZE, transfer.text->size() - transfer.offset);
            xcb_change_property(
                connection.get(),
                XCB_PROP_MODE_REPLACE,
                requestor,
                property,
                transfer.target,
                8,
                size,
                transfer.text->data() + transfer.offset);
            transfer.offset += size;
            if (size == 0) {
                clipboardTransfers.erase(found);
                if (requestor != window && std::ranges::none_of(clipboardTransfers, [requestor](const auto &entry) {
                        return entry.first.first == requestor;
                    })) {
                    const std::uint32_t mask = XCB_EVENT_MASK_NO_EVENT;
                    xcb_change_window_attributes(connection.get(), requestor, XCB_CW_EVENT_MASK, &mask);
                }
            }
            xcb_flush(connection.get());
        }

        void check(xcb_void_cookie_t cookie) {
            if (auto *error = xcb_request_check(connection.get(), cookie)) {
                std::free(error);
                throw std::runtime_error("X11 rejected a window request");
            }
        }

        void setWindowIcon(
            WindowSize size,
            std::span<const std::uint32_t> pixels) {
            const auto [width, height] = size;
            const auto step = width > 128 || height > 128 ? 2 : 1;
            const auto iconWidth = (width + step - 1) / step;
            const auto iconHeight = (height + step - 1) / step;
            std::vector<std::uint32_t> property{
                static_cast<std::uint32_t>(iconWidth),
                static_cast<std::uint32_t>(iconHeight)};
            property.reserve(2 + iconWidth * iconHeight);
            for (int y = 0; y < height; y += step) {
                for (int x = 0; x < width; x += step) {
                    property.push_back(pixels[y * width + x]);
                }
            }
            check(xcb_change_property_checked(
                connection.get(),
                XCB_PROP_MODE_REPLACE,
                window,
                atom("_NET_WM_ICON"),
                XCB_ATOM_CARDINAL,
                32,
                static_cast<std::uint32_t>(property.size()),
                property.data()));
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
