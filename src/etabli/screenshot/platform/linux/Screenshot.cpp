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
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#include <X11/cursorfont.h>
#include <X11/keysym.h>
#include <gio/gio.h>

module etabli.screenshot.capture;

import std;
import etabli.window_handles;
import etabli.locale;
#ifdef ETABLI_SCREENSHOT_WAYLAND
import etabli.screenshot.wayland;
#endif

namespace etabli {
    namespace {
        struct Area {
            int x;
            int y;
            int width;
            int height;
        };

        Area rectangle(
            int x,
            int y,
            int endX,
            int endY) {
            return {std::min(x, endX), std::min(y, endY), std::abs(endX - x), std::abs(endY - y)};
        }

        std::optional<Area> selectX11(
            Display *display,
            Window root,
            bool selectWindow,
            std::stop_token stop) {
            const auto cursor = XCreateFontCursor(display, XC_crosshair);
            const auto pointer = XGrabPointer(
                display,
                root,
                False,
                ButtonPressMask | ButtonReleaseMask | PointerMotionMask,
                GrabModeAsync,
                GrabModeAsync,
                None,
                cursor,
                CurrentTime);
            XFreeCursor(display, cursor);
            if (pointer != GrabSuccess) {
                return {};
            }
            XGrabKeyboard(display, root, False, GrabModeAsync, GrabModeAsync, CurrentTime);
            const auto graphics = XCreateGC(display, root, 0, nullptr);
            XSetFunction(display, graphics, GXxor);
            XSetForeground(
                display,
                graphics,
                WhitePixel(display, DefaultScreen(display)) ^ BlackPixel(display, DefaultScreen(display)));
            XSetSubwindowMode(display, graphics, IncludeInferiors);
            std::optional<Area> selection;
            std::optional<Area> outline;
            const auto draw = [&](const Area &area) {
                XDrawRectangle(display, root, graphics, area.x, area.y, area.width, area.height);
            };
            bool dragging = false;
            int x{};
            int y{};
            while (!stop.stop_requested()) {
                if (!XPending(display)) {
                    std::this_thread::sleep_for(std::chrono::milliseconds{10});
                    continue;
                }
                XEvent event{};
                XNextEvent(display, &event);
                if ((event.type == KeyPress && XLookupKeysym(&event.xkey, 0) == XK_Escape) ||
                    (event.type == ButtonPress && event.xbutton.button == Button3)) {
                    break;
                }
                if (event.type == ButtonPress && event.xbutton.button == Button1) {
                    if (selectWindow) {
                        if (event.xbutton.subwindow != None) {
                            XWindowAttributes attr{};
                            if (XGetWindowAttributes(display, event.xbutton.subwindow, &attr)) {
                                selection = Area{attr.x, attr.y, attr.width, attr.height};
                            }
                        }
                        break;
                    }
                    x = event.xbutton.x_root;
                    y = event.xbutton.y_root;
                    dragging = true;
                }
                if (dragging && event.type == MotionNotify) {
                    if (outline) {
                        draw(*outline);
                    }
                    outline = rectangle(x, y, event.xmotion.x_root, event.xmotion.y_root);
                    draw(*outline);
                    XFlush(display);
                }
                if (dragging && event.type == ButtonRelease && event.xbutton.button == Button1) {
                    selection = rectangle(x, y, event.xbutton.x_root, event.xbutton.y_root);
                    break;
                }
            }
            if (outline) {
                draw(*outline);
            }
            XFreeGC(display, graphics);
            XUngrabKeyboard(display, CurrentTime);
            XUngrabPointer(display, CurrentTime);
            XSync(display, False);
            return selection;
        }

        unsigned char channel(
            unsigned long pixel,
            unsigned long mask) {
            if (mask == 0) {
                return 0;
            }
            const auto shift = std::countr_zero(mask);
            return static_cast<unsigned char>(((pixel & mask) >> shift) * 255 / (mask >> shift));
        }

        ScreenshotResult captureX11(
            ScreenshotOptions options,
            const std::filesystem::path &path,
            std::stop_token stop) {
            const std::unique_ptr<Display, decltype(&XCloseDisplay)> display{XOpenDisplay(nullptr), XCloseDisplay};
            if (!display) {
                return ScreenshotResult::FAILED;
            }
            const auto root = DefaultRootWindow(display.get());
            XWindowAttributes attr{};
            if (!XGetWindowAttributes(display.get(), root, &attr)) {
                return ScreenshotResult::FAILED;
            }
            Area area{0, 0, attr.width, attr.height};
            if (options.mode != ScreenshotMode::SCREEN) {
                const auto selection = selectX11(display.get(), root, options.mode == ScreenshotMode::WINDOW, stop);
                if (!selection) {
                    return ScreenshotResult::CANCELLED;
                }
                area = *selection;
            }
            if (!waitForScreenshot(std::chrono::seconds{options.delay}, stop)) {
                return ScreenshotResult::CANCELLED;
            }
            if (!XGetWindowAttributes(display.get(), root, &attr)) {
                return ScreenshotResult::FAILED;
            }
            const auto right = std::clamp(area.x + area.width, 0, attr.width);
            const auto bottom = std::clamp(area.y + area.height, 0, attr.height);
            area.x = std::clamp(area.x, 0, attr.width);
            area.y = std::clamp(area.y, 0, attr.height);
            area.width = right - area.x;
            area.height = bottom - area.y;
            if (area.width <= 0 || area.height <= 0) {
                return ScreenshotResult::CANCELLED;
            }
            const auto destroy = [](XImage *image) { XDestroyImage(image); };
            const std::unique_ptr<XImage, decltype(destroy)> image{
                XGetImage(display.get(), root, area.x, area.y, area.width, area.height, AllPlanes, ZPixmap),
                destroy};
            if (!image) {
                return ScreenshotResult::FAILED;
            }
            std::vector<unsigned char> pixels(static_cast<std::size_t>(area.width) * area.height * 4);
            auto destination = pixels.begin();
            for (int y = 0; y < area.height; ++y) {
                for (int x = 0; x < area.width; ++x) {
                    const auto pixel = XGetPixel(image.get(), x, y);
                    *destination++ = channel(pixel, image->blue_mask);
                    *destination++ = channel(pixel, image->green_mask);
                    *destination++ = channel(pixel, image->red_mask);
                    *destination++ = 255;
                }
            }
            return writeScreenshotPng(path, area.width, area.height, pixels) ? ScreenshotResult::CAPTURED
                                                                             : ScreenshotResult::FAILED;
        }
    }

    ScreenshotResult captureScreenshot(
        ScreenshotOptions options,
        WindowSystem system,
        [[maybe_unused]] const std::optional<ScreenshotRegion> &region,
        const std::filesystem::path &path,
        std::stop_token stop) {
        if (stop.stop_requested()) {
            return ScreenshotResult::CANCELLED;
        }
        if (system == WindowSystem::wayland) {
#ifdef ETABLI_SCREENSHOT_WAYLAND
            return captureWayland(options, region, path, stop);
#else
            return ScreenshotResult::FAILED;
#endif
        }
        return captureX11(options, path, stop);
    }

    void openScreenshotFile(const std::filesystem::path &path) {
        const std::unique_ptr<GFile, decltype(&g_object_unref)> file{g_file_new_for_path(path.c_str()), g_object_unref};
        const std::unique_ptr<char, decltype(&g_free)> uri{g_file_get_uri(file.get()), g_free};
        if (!uri || !g_app_info_launch_default_for_uri(uri.get(), nullptr, nullptr)) {
            throw std::runtime_error{_T("etabli_launch_failed")};
        }
    }

    std::filesystem::path getScreenshotPicturesDirectory() {
        const auto *pictures = g_get_user_special_dir(G_USER_DIRECTORY_PICTURES);
        return pictures ? std::filesystem::path{pictures} : std::filesystem::path{};
    }
}
