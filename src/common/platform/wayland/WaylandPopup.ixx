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
#include "wlr-layer-shell-client-protocol.h"
#include "xdg-shell-client-protocol.h"

export module etabli.platform.wayland.popup;

import std;
import etabli.geometry_2d;
import etabli.window_event;

export namespace etabli {
    class WaylandPopup {
    public:
        WaylandPopup(
            xdg_wm_base *shell,
            xdg_surface *surface,
            zwlr_layer_surface_v1 *parent,
            wl_seat *seat,
            std::uint32_t serial,
            WindowSize size,
            const Rect &anchor,
            const xdg_popup_listener &listener,
            void *context)
            : shell{shell},
              anchor{anchor},
              requestedSize{size} {
            const auto positioner = makePositioner(size);
            popup.reset(xdg_surface_get_popup(surface, nullptr, positioner.get()));
            if (!popup) {
                throw std::runtime_error("Cannot create Wayland popup");
            }
            xdg_popup_add_listener(popup.get(), &listener, context);
            zwlr_layer_surface_v1_get_popup(parent, popup.get());
            xdg_popup_grab(popup.get(), seat, serial);
        }

        void resize(WindowSize size) {
            if ((size.width == requestedSize.width && size.height == requestedSize.height) ||
                xdg_popup_get_version(popup.get()) < XDG_POPUP_REPOSITION_SINCE_VERSION) {
                return;
            }
            const auto positioner = makePositioner(size);
            xdg_popup_reposition(popup.get(), positioner.get(), ++repositionToken);
            requestedSize = size;
        }

    private:
        xdg_wm_base *shell;
        Rect anchor;
        WindowSize requestedSize;
        std::uint32_t repositionToken{};
        std::unique_ptr<xdg_popup, decltype(&xdg_popup_destroy)> popup{nullptr, xdg_popup_destroy};

        auto makePositioner(WindowSize size) const -> std::unique_ptr<
            xdg_positioner,
            decltype(&xdg_positioner_destroy)> {
            std::unique_ptr<xdg_positioner, decltype(&xdg_positioner_destroy)> positioner{
                xdg_wm_base_create_positioner(shell),
                xdg_positioner_destroy};
            if (!positioner) {
                throw std::runtime_error("Cannot create Wayland popup positioner");
            }
            xdg_positioner_set_size(positioner.get(), size.width, size.height);
            xdg_positioner_set_anchor_rect(
                positioner.get(),
                static_cast<int>(anchor.x),
                static_cast<int>(anchor.y),
                std::max(1, static_cast<int>(anchor.width)),
                std::max(1, static_cast<int>(anchor.height)));
            xdg_positioner_set_anchor(positioner.get(), XDG_POSITIONER_ANCHOR_BOTTOM_LEFT);
            xdg_positioner_set_gravity(positioner.get(), XDG_POSITIONER_GRAVITY_BOTTOM_RIGHT);
            xdg_positioner_set_constraint_adjustment(
                positioner.get(),
                XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_SLIDE_X | XDG_POSITIONER_CONSTRAINT_ADJUSTMENT_FLIP_Y);

            return positioner;
        }
    };
}
