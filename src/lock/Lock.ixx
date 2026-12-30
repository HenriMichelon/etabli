module;

#include "ext-session-lock-client-protocol.h"
#include <cairo.h>
#include <errno.h>
#include <fcntl.h>
#include <locale.h>
#include <poll.h>
#include <string.h>
#include <sys/mman.h>
#include <sys/prctl.h>
#include <unistd.h>
#include <wayland-client.h>
#include <xkbcommon/xkbcommon-compose.h>
#include <xkbcommon/xkbcommon-keysyms.h>
#include <xkbcommon/xkbcommon.h>

export module etabli.lock;

import std;
import etabli.lock.authentication;

export namespace etabli {
    struct LockOutput {
        std::uint32_t name = 0;
        wl_output *output = nullptr;
        wl_surface *surface = nullptr;
        ext_session_lock_surface_v1 *role = nullptr;
        std::uint32_t serial = 0;
        std::uint32_t width = 0;
        std::uint32_t height = 0;
        bool configurePending = false;
    };

    class Lock {
    private:
        int descriptor;
        Authentication authentication;
        wl_display *display = nullptr;
        wl_registry *registry = nullptr;
        wl_compositor *compositor = nullptr;
        wl_shm *shm = nullptr;
        wl_seat *seat = nullptr;
        wl_keyboard *keyboard = nullptr;
        std::uint32_t seatName = 0;
        ext_session_lock_manager_v1 *manager = nullptr;
        ext_session_lock_v1 *lock = nullptr;
        xkb_context *xkbContext = nullptr;
        xkb_state *keyState = nullptr;
        xkb_compose_state *compose = nullptr;
        std::list<LockOutput> outputs;
        std::array<char, 512> password{};
        std::size_t passwordSize = 0;
        bool locked = false;
        bool finished = false;
        bool failed = false;
        bool authenticating = false;
        bool denied = false;
        bool dirty = true;
        bool french = false;

        void clearPassword() {
            explicit_bzero(password.data(), password.size());
            passwordSize = 0;
            if (compose) {
                xkb_compose_state_reset(compose);
            }
        }

        static void closeOutput(LockOutput &output) {
            if (output.role) {
                ext_session_lock_surface_v1_destroy(output.role);
            }
            if (output.surface) {
                wl_surface_destroy(output.surface);
            }
            wl_output_destroy(output.output);
        }

        void addSurface(LockOutput &output) {
            output.surface = wl_compositor_create_surface(compositor);
            if (output.surface) {
                output.role = ext_session_lock_v1_get_lock_surface(lock, output.surface, output.output);
            }
            if (!output.role) {
                failed = true;
                return;
            }
            static constexpr ext_session_lock_surface_v1_listener listener{
                [](void *data, ext_session_lock_surface_v1 *, uint32_t serial, uint32_t width, uint32_t height) {
                    auto &output = *static_cast<LockOutput *>(data);
                    output.serial = serial;
                    output.width = width;
                    output.height = height;
                    output.configurePending = true;
                },
            };
            ext_session_lock_surface_v1_add_listener(output.role, &listener, &output);
        }

        static void registryGlobal(
            void *data,
            wl_registry *registry,
            uint32_t name,
            const char *interfaceName,
            uint32_t version) {
            auto &client = *static_cast<Lock *>(data);
            const std::string_view interface{interfaceName};
            if (interface == wl_compositor_interface.name) {
                client.compositor = static_cast<wl_compositor *>(
                    wl_registry_bind(registry, name, &wl_compositor_interface, 1));
            } else if (interface == wl_shm_interface.name) {
                client.shm = static_cast<wl_shm *>(wl_registry_bind(registry, name, &wl_shm_interface, 1));
            } else if (interface == ext_session_lock_manager_v1_interface.name) {
                client.manager = static_cast<ext_session_lock_manager_v1 *>(
                    wl_registry_bind(registry, name, &ext_session_lock_manager_v1_interface, 1));
            } else if (interface == wl_output_interface.name) {
                auto *output = static_cast<wl_output *>(wl_registry_bind(registry, name, &wl_output_interface, 1));
                if (!output) {
                    client.failed = true;
                    return;
                }
                client.outputs.push_back({.name = name, .output = output});
                if (client.lock) {
                    client.addSurface(client.outputs.back());
                }
            } else if (interface == wl_seat_interface.name && !client.seat) {
                client.seat = static_cast<wl_seat *>(
                    wl_registry_bind(registry, name, &wl_seat_interface, std::min(version, 4u)));
                if (client.seat) {
                    client.seatName = name;
                    static constexpr wl_seat_listener listener{seatCapabilities, [](void *, wl_seat *, const char *) {
                                                               }};
                    wl_seat_add_listener(client.seat, &listener, &client);
                }
            }
        }

        static void registryRemoved(
            void *data,
            wl_registry *,
            uint32_t name) {
            auto &client = *static_cast<Lock *>(data);
            const auto output = std::ranges::find(client.outputs, name, &LockOutput::name);
            if (output != client.outputs.end()) {
                closeOutput(*output);
                client.outputs.erase(output);
            } else if (name == client.seatName) {
                client.removeKeyboard();
                wl_seat_destroy(client.seat);
                client.seat = nullptr;
                client.seatName = 0;
            }
        }

        void removeKeyboard() {
            if (keyboard) {
                if (wl_keyboard_get_version(keyboard) >= WL_KEYBOARD_RELEASE_SINCE_VERSION) {
                    wl_keyboard_release(keyboard);
                } else {
                    wl_keyboard_destroy(keyboard);
                }
                keyboard = nullptr;
            }
            xkb_state_unref(keyState);
            keyState = nullptr;
            clearPassword();
            dirty = true;
        }

        static void seatCapabilities(
            void *data,
            wl_seat *seat,
            uint32_t capabilities) {
            auto &client = *static_cast<Lock *>(data);
            if (!(capabilities & WL_SEAT_CAPABILITY_KEYBOARD)) {
                client.removeKeyboard();
                return;
            }
            if (client.keyboard) {
                return;
            }
            client.keyboard = wl_seat_get_keyboard(seat);
            if (!client.keyboard) {
                client.failed = true;
                return;
            }
            static constexpr wl_keyboard_listener listener{
                keyboardKeymap,
                [](void *, wl_keyboard *, uint32_t, wl_surface *, wl_array *) {},
                [](void *, wl_keyboard *, uint32_t, wl_surface *) {},
                keyboardKey,
                keyboardModifiers,
                [](void *, wl_keyboard *, int32_t, int32_t) {},
            };
            wl_keyboard_add_listener(client.keyboard, &listener, &client);
        }

        static void keyboardKeymap(
            void *data,
            wl_keyboard *,
            uint32_t format,
            int32_t fd,
            uint32_t size) {
            auto &client = *static_cast<Lock *>(data);
            xkb_state_unref(client.keyState);
            client.keyState = nullptr;
            if (format == WL_KEYBOARD_KEYMAP_FORMAT_XKB_V1 && size > 1) {
                void *mapping = mmap(nullptr, size, PROT_READ, MAP_PRIVATE, fd, 0);
                if (mapping != MAP_FAILED) {
                    auto *keymap = xkb_keymap_new_from_buffer(
                        client.xkbContext,
                        static_cast<const char *>(mapping),
                        size - 1,
                        XKB_KEYMAP_FORMAT_TEXT_V1,
                        XKB_KEYMAP_COMPILE_NO_FLAGS);
                    if (keymap) {
                        client.keyState = xkb_state_new(keymap);
                        xkb_keymap_unref(keymap);
                    }
                    munmap(mapping, size);
                }
            }
            close(fd);
        }

        static void keyboardModifiers(
            void *data,
            wl_keyboard *,
            uint32_t,
            uint32_t depressed,
            uint32_t latched,
            uint32_t locked,
            uint32_t group) {
            auto &client = *static_cast<Lock *>(data);
            if (client.keyState) {
                xkb_state_update_mask(client.keyState, depressed, latched, locked, 0, 0, group);
            }
        }

        static void keyboardKey(
            void *data,
            wl_keyboard *,
            uint32_t,
            uint32_t,
            uint32_t key,
            uint32_t state) {
            auto &client = *static_cast<Lock *>(data);
            if (state == WL_KEYBOARD_KEY_STATE_PRESSED && client.keyState && client.locked && !client.authenticating) {
                client.handleKey(key + 8);
            }
        }

        void handleKey(xkb_keycode_t key) {
            const auto symbol = xkb_state_key_get_one_sym(keyState, key);
            switch (symbol) {
            case XKB_KEY_Return:
            case XKB_KEY_KP_Enter:
                if (passwordSize) {
                    authenticating = authentication.start({password.data(), passwordSize});
                    denied = !authenticating;
                    clearPassword();
                }
                break;
            case XKB_KEY_Escape:
                denied = false;
                clearPassword();
                break;
            case XKB_KEY_BackSpace:
                if (compose && xkb_compose_state_get_status(compose) == XKB_COMPOSE_COMPOSING) {
                    xkb_compose_state_reset(compose);
                    break;
                }
                if (passwordSize) {
                    do {
                        --passwordSize;
                    } while (passwordSize && (static_cast<unsigned char>(password[passwordSize]) & 0xC0) == 0x80);
                    explicit_bzero(password.data() + passwordSize, password.size() - passwordSize);
                }
                break;
            default:
                appendKey(key, symbol);
                break;
            }
            dirty = true;
        }

        void appendKey(
            xkb_keycode_t key,
            xkb_keysym_t symbol) {
            std::array<char, 64> text{};
            int count = 0;
            if (compose && xkb_compose_state_feed(compose, symbol) == XKB_COMPOSE_FEED_ACCEPTED) {
                switch (xkb_compose_state_get_status(compose)) {
                case XKB_COMPOSE_COMPOSING:
                    return;
                case XKB_COMPOSE_CANCELLED:
                    xkb_compose_state_reset(compose);
                    return;
                case XKB_COMPOSE_COMPOSED:
                    count = xkb_compose_state_get_utf8(compose, text.data(), text.size());
                    xkb_compose_state_reset(compose);
                    break;
                case XKB_COMPOSE_NOTHING:
                    break;
                }
            }
            if (!count) {
                count = xkb_state_key_get_utf8(keyState, key, text.data(), text.size());
            }
            if (count > 0 && static_cast<std::size_t>(count) < text.size() &&
                static_cast<unsigned char>(text[0]) >= 0x20 && text[0] != 0x7f &&
                passwordSize + static_cast<std::size_t>(count) < password.size()) {
                std::memcpy(password.data() + passwordSize, text.data(), static_cast<std::size_t>(count));
                passwordSize += static_cast<std::size_t>(count);
                denied = false;
            }
            explicit_bzero(text.data(), text.size());
        }

        static void drawText(
            cairo_t *context,
            const char *text,
            double y,
            double size) {
            cairo_set_font_size(context, size);
            cairo_text_extents_t extents{};
            cairo_text_extents(context, text, &extents);
            cairo_move_to(context, -extents.width / 2 - extents.x_bearing, y);
            cairo_show_text(context, text);
        }

        void paint(
            void *pixels,
            int width,
            int height,
            int stride) const {
            auto *image = cairo_image_surface_create_for_data(
                static_cast<unsigned char *>(pixels),
                CAIRO_FORMAT_RGB24,
                width,
                height,
                stride);
            auto *context = cairo_create(image);
            cairo_set_source_rgb(context, 0.075, 0.11, 0.15);
            cairo_paint(context);
            cairo_translate(context, width / 2.0, height / 2.0);
            const double scale = std::min({width / 400.0, height / 220.0, 1.5});
            cairo_scale(context, scale, scale);
            cairo_set_source_rgb(context, 0.15, 0.20, 0.26);
            cairo_rectangle(context, -166, -77, 332, 154);
            cairo_fill(context);
            cairo_set_source_rgb(context, 0.91, 0.93, 0.96);
            cairo_select_font_face(context, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_BOLD);
            drawText(context, french ? "Session verrouillée" : "Session locked", -34, 24);
            cairo_select_font_face(context, "Sans", CAIRO_FONT_SLANT_NORMAL, CAIRO_FONT_WEIGHT_NORMAL);
            cairo_set_source_rgb(context, 0.08, 0.12, 0.17);
            cairo_rectangle(context, -132, -18, 264, 38);
            cairo_fill(context);
            cairo_set_source_rgb(context, 0.78, 0.84, 0.91);
            drawText(context, passwordSize ? "••••••••" : (french ? "Mot de passe" : "Password"), 7, 17);
            const char *status = french ? "Entrée pour déverrouiller" : "Press Enter to unlock";
            if (authenticating) {
                status = french ? "Vérification…" : "Checking…";
            } else if (denied) {
                status = french ? "Authentification refusée" : "Authentication failed";
                cairo_set_source_rgb(context, 1.0, 0.64, 0.60);
            }
            drawText(context, status, 47, 15);
            cairo_destroy(context);
            cairo_surface_destroy(image);
        }

        bool draw(LockOutput &output) const {
            if (!output.width || !output.height || output.width > 32768 || output.height > 32768) {
                return false;
            }
            const auto width = static_cast<int>(output.width);
            const auto height = static_cast<int>(output.height);
            const int stride = cairo_format_stride_for_width(CAIRO_FORMAT_RGB24, width);
            if (stride <= 0 || height > std::numeric_limits<int>::max() / stride) {
                return false;
            }
            const int size = stride * height;
            const int fd = memfd_create("etabli-lock", MFD_CLOEXEC | MFD_ALLOW_SEALING);
            if (fd < 0) {
                return false;
            }
            if (ftruncate(fd, size) < 0 || fcntl(fd, F_ADD_SEALS, F_SEAL_SHRINK | F_SEAL_GROW) < 0) {
                close(fd);
                return false;
            }
            void *pixels = mmap(nullptr, static_cast<std::size_t>(size), PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
            if (pixels == MAP_FAILED) {
                close(fd);
                return false;
            }
            paint(pixels, width, height, stride);
            munmap(pixels, static_cast<std::size_t>(size));
            auto *pool = wl_shm_create_pool(shm, fd, size);
            close(fd);
            if (!pool) {
                return false;
            }
            auto *buffer = wl_shm_pool_create_buffer(pool, 0, width, height, stride, WL_SHM_FORMAT_XRGB8888);
            wl_shm_pool_destroy(pool);
            if (!buffer) {
                return false;
            }
            if (output.configurePending) {
                ext_session_lock_surface_v1_ack_configure(output.role, output.serial);
                output.configurePending = false;
            }
            wl_surface_attach(output.surface, buffer, 0, 0);
            wl_surface_damage(output.surface, 0, 0, width, height);
            wl_surface_commit(output.surface);
            wl_buffer_destroy(buffer);
            return true;
        }

        bool dispatch() {
            if (wl_display_prepare_read(display) != 0) {
                return wl_display_dispatch_pending(display) >= 0;
            }
            const int flushed = wl_display_flush(display);
            if (flushed < 0 && errno != EAGAIN) {
                wl_display_cancel_read(display);
                return false;
            }
            pollfd descriptors[] = {
                {wl_display_get_fd(display), static_cast<short>(flushed < 0 ? POLLIN | POLLOUT : POLLIN), 0},
                {authentication.descriptor(), POLLIN, 0},
            };
            int ready;
            do {
                ready = poll(descriptors, 2, -1);
            } while (ready < 0 && errno == EINTR);
            if (ready > 0 && (descriptors[0].revents & POLLIN)) {
                if (wl_display_read_events(display) < 0 || wl_display_dispatch_pending(display) < 0) {
                    return false;
                }
            } else {
                wl_display_cancel_read(display);
                if (ready < 0 || (descriptors[0].revents & (POLLERR | POLLHUP | POLLNVAL))) {
                    return false;
                }
            }
            if (descriptors[1].revents & POLLIN) {
                authenticating = false;
                if (authentication.finish() && locked && !finished) {
                    ext_session_lock_v1_unlock_and_destroy(lock);
                    lock = nullptr;
                    finished = true;
                    return wl_display_roundtrip(display) >= 0;
                }
                denied = true;
                dirty = true;
            }
            return true;
        }

    public:
        Lock(int descriptor) : descriptor{descriptor} {}

        ~Lock() {
            removeKeyboard();
            for (auto &output : outputs) {
                closeOutput(output);
            }
            if (lock) {
                if (locked) {
                    wl_proxy_destroy(reinterpret_cast<wl_proxy *>(lock));
                } else {
                    ext_session_lock_v1_destroy(lock);
                }
            }
            if (manager) {
                ext_session_lock_manager_v1_destroy(manager);
            }
            if (seat) {
                wl_seat_destroy(seat);
            }
            if (shm) {
                wl_shm_destroy(shm);
            }
            if (compositor) {
                wl_compositor_destroy(compositor);
            }
            if (registry) {
                wl_registry_destroy(registry);
            }
            if (display) {
                wl_display_disconnect(display);
            }
            xkb_compose_state_unref(compose);
            xkb_context_unref(xkbContext);
        }

        int run() {
            if (authentication.descriptor() < 0 || prctl(PR_SET_DUMPABLE, 0, 0, 0, 0) < 0 ||
                fcntl(descriptor, F_SETFD, FD_CLOEXEC) < 0) {
                return 1;
            }
            display = wl_display_connect_to_fd(descriptor);
            xkbContext = xkb_context_new(XKB_CONTEXT_NO_FLAGS);
            const char *locale = setlocale(LC_MESSAGES, "");
            french = locale && std::string_view{locale}.starts_with("fr");
            if (!display || !xkbContext) {
                return 1;
            }
            if (const char *inputLocale = setlocale(LC_CTYPE, "")) {
                auto *table = xkb_compose_table_new_from_locale(xkbContext, inputLocale, XKB_COMPOSE_COMPILE_NO_FLAGS);
                if (table) {
                    compose = xkb_compose_state_new(table, XKB_COMPOSE_STATE_NO_FLAGS);
                    xkb_compose_table_unref(table);
                }
            }
            registry = wl_display_get_registry(display);
            if (!registry) {
                return 1;
            }
            static constexpr wl_registry_listener registryListener{registryGlobal, registryRemoved};
            wl_registry_add_listener(registry, &registryListener, this);
            if (wl_display_roundtrip(display) < 0 || failed || !manager || !compositor || !shm) {
                return 1;
            }
            lock = ext_session_lock_manager_v1_lock(manager);
            if (!lock) {
                return 1;
            }
            static constexpr ext_session_lock_v1_listener lockListener{
                [](void *data, ext_session_lock_v1 *) { static_cast<Lock *>(data)->locked = true; },
                [](void *data, ext_session_lock_v1 *) { static_cast<Lock *>(data)->finished = true; },
            };
            ext_session_lock_v1_add_listener(lock, &lockListener, this);
            for (auto &output : outputs) {
                addSurface(output);
            }
            while (!finished && !failed) {
                for (auto &output : outputs) {
                    if (output.width && output.height && (dirty || output.configurePending) && !draw(output)) {
                        return 1;
                    }
                }
                dirty = false;
                if (!dispatch()) {
                    return 1;
                }
            }
            return finished && !lock ? 0 : 1;
        }
    };
}
