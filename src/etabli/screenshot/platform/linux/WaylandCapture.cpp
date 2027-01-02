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
#include <cerrno>
#include <poll.h>
#include <sys/mman.h>
#include <unistd.h>
#include <wayland-client.h>

module etabli.screenshot.wayland;

import std;
import etabli.screenshot.capture;

extern "C" {
extern const wl_interface zwlr_screencopy_manager_v1_interface;
extern const wl_interface zwlr_screencopy_frame_v1_interface;
extern const wl_interface zxdg_output_manager_v1_interface;
extern const wl_interface zxdg_output_v1_interface;
}

namespace etabli {
    namespace {
        struct Area {
            int x{};
            int y{};
            int width{};
            int height{};

            bool valid() const { return width > 0 && height > 0; }
            bool contains(
                int px,
                int py) const {
                return px >= x && py >= y && px < x + width && py < y + height;
            }
        };

        Area intersection(
            const Area &a,
            const Area &b) {
            const auto x = std::max(a.x, b.x);
            const auto y = std::max(a.y, b.y);
            return {x, y, std::min(a.x + a.width, b.x + b.width) - x, std::min(a.y + a.height, b.y + b.height) - y};
        }

        struct ProtocolDestructor {
            unsigned opcode;

            void operator()(wl_proxy *proxy) const {
                wl_proxy_marshal_flags(proxy, opcode, nullptr, wl_proxy_get_version(proxy), WL_MARSHAL_FLAG_DESTROY);
            }
        };

        using ProtocolObject = std::unique_ptr<wl_proxy, ProtocolDestructor>;

        template <class Listener>
        void listen(
            wl_proxy *proxy,
            const Listener &listener,
            void *data) {
            wl_proxy_add_listener(proxy, reinterpret_cast<void (**)(void)>(const_cast<Listener *>(&listener)), data);
        }

        struct Output {
            std::unique_ptr<wl_output, decltype(&wl_output_destroy)> native{nullptr, wl_output_destroy};
            ProtocolObject logical{nullptr, ProtocolDestructor{0}};
            Area area;
            int modeWidth{};
            int modeHeight{};
            int scale{1};
            int transform{WL_OUTPUT_TRANSFORM_NORMAL};
            bool positioned{};
            bool sized{};

            bool rotated() const { return (transform & 1) != 0; }

            void complete() {
                if (!sized) {
                    area.width = (rotated() ? modeHeight : modeWidth) / scale;
                    area.height = (rotated() ? modeWidth : modeHeight) / scale;
                }
            }
        };

        struct Frame {
            wl_shm *shm{};
            ProtocolObject proxy{nullptr, ProtocolDestructor{1}};
            std::unique_ptr<wl_buffer, decltype(&wl_buffer_destroy)> buffer{nullptr, wl_buffer_destroy};
            void *memory{MAP_FAILED};
            std::size_t length{};
            int width{};
            int height{};
            int stride{};
            unsigned format{};
            bool inverted{};
            bool done{};
            bool failed{};

            ~Frame() {
                if (memory != MAP_FAILED) {
                    munmap(memory, length);
                }
            }

            void createBuffer(
                unsigned type,
                unsigned w,
                unsigned h,
                unsigned pitch) {
                if ((type != WL_SHM_FORMAT_XRGB8888 && type != WL_SHM_FORMAT_ARGB8888 &&
                     type != WL_SHM_FORMAT_XBGR8888 && type != WL_SHM_FORMAT_ABGR8888) ||
                    w == 0 || h == 0 || w > 32768 || h > 32768 || pitch < w * 4 ||
                    static_cast<std::uint64_t>(pitch) * h > std::numeric_limits<int>::max()) {
                    failed = true;
                    done = true;
                    return;
                }
                width = w;
                height = h;
                stride = pitch;
                format = type;
                length = static_cast<std::size_t>(pitch) * h;
                const auto fd = memfd_create("etabli-screenshot", MFD_CLOEXEC);
                if (fd < 0) {
                    failed = true;
                    done = true;
                    return;
                }
                if (ftruncate(fd, static_cast<off_t>(length)) == 0) {
                    memory = mmap(nullptr, length, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
                    if (memory != MAP_FAILED) {
                        auto *pool = wl_shm_create_pool(shm, fd, static_cast<int>(length));
                        if (pool) {
                            buffer.reset(wl_shm_pool_create_buffer(pool, 0, width, height, stride, format));
                            wl_shm_pool_destroy(pool);
                        }
                    }
                }
                close(fd);
                if (!buffer) {
                    failed = true;
                    done = true;
                    return;
                }
                wl_proxy_marshal_flags(proxy.get(), 0, nullptr, wl_proxy_get_version(proxy.get()), 0, buffer.get());
            }

            std::array<
                unsigned char,
                4>
            pixel(
                int x,
                int y,
                const Output &output) const {
                const int transform = output.transform;
                switch (transform & 3) {
                case WL_OUTPUT_TRANSFORM_90:
                    std::tie(x, y) = std::pair{y, height - 1 - x};
                    break;
                case WL_OUTPUT_TRANSFORM_180:
                    x = width - 1 - x;
                    y = height - 1 - y;
                    break;
                case WL_OUTPUT_TRANSFORM_270:
                    std::tie(x, y) = std::pair{width - 1 - y, x};
                    break;
                default:
                    break;
                }
                if (transform >= WL_OUTPUT_TRANSFORM_FLIPPED) {
                    x = width - 1 - x;
                }
                if (inverted) {
                    y = height - 1 - y;
                }
                const auto *pixels = static_cast<const unsigned char *>(memory);
                const auto *color = pixels + static_cast<std::size_t>(y) * stride + x * 4;
                if (format == WL_SHM_FORMAT_XBGR8888 || format == WL_SHM_FORMAT_ABGR8888) {
                    return {color[2], color[1], color[0], 255};
                }
                return {color[0], color[1], color[2], 255};
            }
        };

        struct Desktop {
            Area area;
            int width{};
            int height{};
            std::vector<unsigned char> pixels;
        };

        class CaptureConnection {
        public:
            bool connect() {
                if (!display) {
                    return false;
                }
                registry.reset(wl_display_get_registry(display.get()));
                if (!registry) {
                    return false;
                }
                static constexpr wl_registry_listener registryListener{
                    [](void *user, wl_registry *registry, uint32_t name, const char *interfaceName, uint32_t version) {
                        auto &connection = *static_cast<CaptureConnection *>(user);
                        try {
                            connection.bindGlobal(registry, name, interfaceName, version);
                        } catch (const std::exception &) {
                            connection.registrationFailed = true;
                        }
                    },
                    [](void *, wl_registry *, uint32_t) {}};

                wl_registry_add_listener(registry.get(), &registryListener, this);
                if (wl_display_roundtrip(display.get()) < 0 || registrationFailed || !manager || !shm) {
                    return false;
                }
                if (logicalManager) {
                    for (auto &output : outputs) {
                        bindLogical(*output);
                    }
                }
                if (wl_display_roundtrip(display.get()) < 0) {
                    return false;
                }
                for (auto &output : outputs) {
                    output->complete();
                }
                return std::ranges::any_of(outputs, [](const auto &output) { return output->area.valid(); });
            }

            std::optional<Desktop> capture(
                std::optional<Area> selection,
                std::stop_token stop) {
                auto bounds = desktopArea();
                if (selection) {
                    bounds = intersection(bounds, *selection);
                }
                if (!bounds.valid()) {
                    return {};
                }
                std::vector<std::pair<Output *, std::unique_ptr<Frame>>> frames;
                for (auto &output : outputs) {
                    if (intersection(bounds, output->area).valid()) {
                        auto frame = requestFrame(*output);
                        if (!frame) {
                            return {};
                        }
                        frames.emplace_back(output.get(), std::move(frame));
                    }
                }
                if (frames.empty()) {
                    return {};
                }
                const auto deadline = std::chrono::steady_clock::now() + std::chrono::seconds{5};
                const auto complete = [&] {
                    return std::ranges::all_of(frames, [](const auto &item) { return item.second->done; });
                };
                while (!complete()) {
                    if (stop.stop_requested() || std::chrono::steady_clock::now() >= deadline ||
                        wl_display_dispatch_pending(display.get()) < 0) {
                        return {};
                    }
                    if (complete()) {
                        break;
                    }
                    const auto flushed = wl_display_flush(display.get());
                    if (flushed < 0 && errno != EAGAIN) {
                        return {};
                    }
                    pollfd descriptor{
                        wl_display_get_fd(display.get()),
                        static_cast<short>(POLLIN | (flushed < 0 ? POLLOUT : 0)),
                        0};
                    const auto ready = poll(&descriptor, 1, 50);
                    if (ready < 0 && errno == EINTR) {
                        continue;
                    }
                    if (ready < 0 || descriptor.revents & (POLLERR | POLLHUP | POLLNVAL) ||
                        ((descriptor.revents & POLLIN) && wl_display_dispatch(display.get()) < 0)) {
                        return {};
                    }
                }
                if (std::ranges::any_of(frames, [](const auto &item) { return item.second->failed; })) {
                    return {};
                }
                return compose(bounds, frames);
            }

        private:
            std::unique_ptr<wl_display, decltype(&wl_display_disconnect)> display{
                wl_display_connect(nullptr), wl_display_disconnect};
            std::unique_ptr<wl_registry, decltype(&wl_registry_destroy)> registry{nullptr, wl_registry_destroy};
            std::unique_ptr<wl_shm, decltype(&wl_shm_destroy)> shm{nullptr, wl_shm_destroy};
            ProtocolObject manager{nullptr, ProtocolDestructor{2}};
            ProtocolObject logicalManager{nullptr, ProtocolDestructor{0}};
            std::vector<std::unique_ptr<Output>> outputs;

            bool registrationFailed{};

            void bindGlobal(
                wl_registry *registry,
                uint32_t name,
                const char *interfaceName,
                uint32_t version) {
                const std::string_view interface{interfaceName};
                if (interface == zwlr_screencopy_manager_v1_interface.name) {
                    manager.reset(
                        static_cast<wl_proxy *>(
                            wl_registry_bind(registry, name, &zwlr_screencopy_manager_v1_interface, 1)));
                } else if (interface == zxdg_output_manager_v1_interface.name) {
                    logicalManager.reset(
                        static_cast<wl_proxy *>(
                            wl_registry_bind(registry, name, &zxdg_output_manager_v1_interface, 1)));
                } else if (interface == wl_shm_interface.name) {
                    shm.reset(static_cast<wl_shm *>(wl_registry_bind(registry, name, &wl_shm_interface, 1)));
                } else if (interface == wl_output_interface.name) {
                    auto output = std::make_unique<Output>();
                    output->native.reset(
                        static_cast<wl_output *>(
                            wl_registry_bind(registry, name, &wl_output_interface, std::min(2u, version))));
                    if (!output->native) {
                        return;
                    }
                    static constexpr wl_output_listener listener{
                        .geometry =
                            [](void *user,
                               wl_output *,
                               int32_t x,
                               int32_t y,
                               int32_t,
                               int32_t,
                               int32_t,
                               const char *,
                               const char *,
                               int32_t transform) {
                                auto &item = *static_cast<Output *>(user);
                                if (!item.positioned) {
                                    item.area.x = x;
                                    item.area.y = y;
                                }
                                item.transform = transform;
                            },
                        .mode =
                            [](void *user, wl_output *, uint32_t flags, int32_t width, int32_t height, int32_t) {
                                if (flags & WL_OUTPUT_MODE_CURRENT) {
                                    auto &item = *static_cast<Output *>(user);
                                    item.modeWidth = width;
                                    item.modeHeight = height;
                                }
                            },
                        .done = [](void *, wl_output *) {},
                        .scale = [](void *user,
                                    wl_output *,
                                    int32_t scale) { static_cast<Output *>(user)->scale = std::max(1, scale); }};
                    wl_output_add_listener(output->native.get(), &listener, output.get());
                    outputs.push_back(std::move(output));
                }
            }

            void bindLogical(Output &output) {
                output.logical.reset(wl_proxy_marshal_flags(
                    logicalManager.get(),
                    1,
                    &zxdg_output_v1_interface,
                    1,
                    0,
                    nullptr,
                    output.native.get()));
                if (!output.logical) {
                    return;
                }
                static constexpr struct {
                    void (*position)(
                        void *,
                        wl_proxy *,
                        int32_t,
                        int32_t);
                    void (*size)(
                        void *,
                        wl_proxy *,
                        int32_t,
                        int32_t);
                    void (*done)(
                        void *,
                        wl_proxy *);
                } listener{
                    [](void *data, wl_proxy *, int32_t x, int32_t y) {
                        auto &item = *static_cast<Output *>(data);
                        item.area.x = x;
                        item.area.y = y;
                        item.positioned = true;
                    },
                    [](void *data, wl_proxy *, int32_t width, int32_t height) {
                        auto &item = *static_cast<Output *>(data);
                        item.area.width = width;
                        item.area.height = height;
                        item.sized = true;
                    },
                    [](void *, wl_proxy *) {}};
                listen(output.logical.get(), listener, &output);
            }

            std::unique_ptr<Frame> requestFrame(Output &output) {
                auto frame = std::make_unique<Frame>();
                frame->shm = shm.get();
                frame->proxy.reset(wl_proxy_marshal_flags(
                    manager.get(),
                    0,
                    &zwlr_screencopy_frame_v1_interface,
                    1,
                    0,
                    nullptr,
                    0,
                    output.native.get()));
                if (!frame->proxy) {
                    return {};
                }
                static constexpr struct {
                    void (*buffer)(
                        void *,
                        wl_proxy *,
                        uint32_t,
                        uint32_t,
                        uint32_t,
                        uint32_t);
                    void (*flags)(
                        void *,
                        wl_proxy *,
                        uint32_t);
                    void (*ready)(
                        void *,
                        wl_proxy *,
                        uint32_t,
                        uint32_t,
                        uint32_t);
                    void (*failed)(
                        void *,
                        wl_proxy *);
                } listener{
                    [](void *data, wl_proxy *, uint32_t format, uint32_t width, uint32_t height, uint32_t stride) {
                        static_cast<Frame *>(data)->createBuffer(format, width, height, stride);
                    },
                    [](void *data, wl_proxy *, uint32_t flags) {
                        static_cast<Frame *>(data)->inverted = (flags & 1u) != 0;
                    },
                    [](void *data, wl_proxy *, uint32_t, uint32_t, uint32_t) {
                        static_cast<Frame *>(data)->done = true;
                    },
                    [](void *data, wl_proxy *) {
                        auto &frame = *static_cast<Frame *>(data);
                        frame.failed = true;
                        frame.done = true;
                    }};
                listen(frame->proxy.get(), listener, frame.get());
                return frame;
            }

            Area desktopArea() const {
                Area combined{};
                for (const auto &output : outputs) {
                    const auto &area = output->area;
                    if (!area.valid()) {
                        continue;
                    }
                    if (!combined.valid()) {
                        combined = area;
                        continue;
                    }
                    const auto x = std::min(combined.x, area.x);
                    const auto y = std::min(combined.y, area.y);
                    combined = {
                        x,
                        y,
                        std::max(combined.x + combined.width, area.x + area.width) - x,
                        std::max(combined.y + combined.height, area.y + area.height) - y};
                }
                return combined;
            }

            static std::optional<Desktop> compose(
                Area bounds,
                const std::vector<std::pair<
                    Output *,
                    std::unique_ptr<Frame>>> &frames) {
                double scale = 1.0;
                for (const auto &[output, frame] : frames) {
                    const auto width = output->rotated() ? frame->height : frame->width;
                    const auto height = output->rotated() ? frame->width : frame->height;
                    scale = std::max({scale, double(width) / output->area.width, double(height) / output->area.height});
                }
                const double width = std::round(bounds.width * scale);
                const double height = std::round(bounds.height * scale);
                if (width < 1 || height < 1 || width > 32768 || height > 32768 || width * height > 100'000'000) {
                    return {};
                }
                Desktop desktop{
                    bounds,
                    int(width),
                    int(height),
                    std::vector<unsigned char>(static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4)};
                for (std::size_t index = 3; index < desktop.pixels.size(); index += 4) {
                    desktop.pixels[index] = 255;
                }
                for (const auto &[output, frame] : frames) {
                    const auto visible = intersection(bounds, output->area);
                    const auto &area = output->area;
                    const int sourceWidth = output->rotated() ? frame->height : frame->width;
                    const int sourceHeight = output->rotated() ? frame->width : frame->height;
                    const int left = std::round((visible.x - bounds.x) * scale);
                    const int top = std::round((visible.y - bounds.y) * scale);
                    const int right = std::round((visible.x + visible.width - bounds.x) * scale);
                    const int bottom = std::round((visible.y + visible.height - bounds.y) * scale);
                    for (int y = top; y < bottom; ++y) {
                        const int sourceY = std::clamp(
                            int((bounds.y + (y + 0.5) / scale - area.y) * sourceHeight / area.height),
                            0,
                            sourceHeight - 1);
                        for (int x = left; x < right; ++x) {
                            const int sourceX = std::clamp(
                                int((bounds.x + (x + 0.5) / scale - area.x) * sourceWidth / area.width),
                                0,
                                sourceWidth - 1);
                            const auto pixel = frame->pixel(sourceX, sourceY, *output);
                            const auto index = (static_cast<std::size_t>(y) * desktop.width + x) * 4;
                            std::ranges::copy(pixel, desktop.pixels.begin() + index);
                        }
                    }
                }
                return desktop;
            }
        };

    }

    std::expected<
        WaylandScreenshotPreview,
        ScreenshotResult>
    captureWaylandPreview(
        ScreenshotMode mode,
        const std::optional<std::string> &windows,
        const std::filesystem::path &path) {
        std::optional<std::vector<ScreenshotRegion>> targets;
        if (mode == ScreenshotMode::WINDOW) {
            if (!windows) {
                return std::unexpected{ScreenshotResult::FAILED};
            }
            targets.emplace();
            std::istringstream rectangles{*windows};
            ScreenshotRegion candidate{};
            char comma{};
            char separator{};
            while (rectangles >> candidate.x >> comma >> candidate.y >> candidate.width >> separator >>
                   candidate.height) {
                if (comma == ',' && separator == 'x' && candidate.width > 0 && candidate.height > 0) {
                    targets->push_back(candidate);
                }
            }
            if (targets->empty()) {
                return std::unexpected{ScreenshotResult::CANCELLED};
            }
        }

        CaptureConnection connection;
        if (!connection.connect()) {
            return std::unexpected{ScreenshotResult::FAILED};
        }
        const auto desktop = connection.capture({}, {});
        if (!desktop || !writeScreenshotPng(path, desktop->width, desktop->height, desktop->pixels)) {
            return std::unexpected{ScreenshotResult::FAILED};
        }
        const auto &area = desktop->area;
        return WaylandScreenshotPreview{{area.x, area.y, area.width, area.height}, std::move(targets)};
    }

    ScreenshotResult captureWayland(
        ScreenshotOptions options,
        const std::optional<ScreenshotRegion> &region,
        const std::filesystem::path &path,
        std::stop_token stop) {
        const auto selection = region ? std::optional{Area{region->x, region->y, region->width, region->height}}
                                      : std::nullopt;
        if (!waitForScreenshot(std::chrono::seconds{options.delay}, stop)) {
            return ScreenshotResult::CANCELLED;
        }
        CaptureConnection connection;
        if (!connection.connect()) {
            return ScreenshotResult::FAILED;
        }
        const auto image = connection.capture(selection, stop);
        if (!image) {
            return stop.stop_requested() ? ScreenshotResult::CANCELLED : ScreenshotResult::FAILED;
        }
        return writeScreenshotPng(path, image->width, image->height, image->pixels) ? ScreenshotResult::CAPTURED
                                                                                    : ScreenshotResult::FAILED;
    }
}
