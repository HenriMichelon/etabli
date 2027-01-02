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

export module etabli.window_decoration_metrics;

import std;

export namespace etabli {
    template <typename Length> struct WindowDecorationMetrics {
        Length titleButtonSize{18};
        Length titleIconSize{11};
        Length resizeBarHeight{18};
        Length resizeIconSize{10};
        Length padding{2};
        Length titleButtonGap{2};

        Length resizeGripSize() const { return resizeBarHeight; }
        Length titleMargin() const { return padding + Length{2}; }

        Length titleButtonExtent(
            Length width,
            int rightButtons) const {
            const auto gaps = std::max(0, rightButtons - 1);
            const auto available = width - 2 * titleMargin() - gaps * titleButtonGap;
            return std::clamp(available / (rightButtons + 1), Length{1}, titleButtonSize);
        }

        Length rightTitleButtonX(
            Length width,
            int fromRight,
            Length extent) const {
            return width - titleMargin() - fromRight * extent - (fromRight - 1) * titleButtonGap;
        }

        Length titleButtonTop(
            Length height,
            Length extent) const {
            return (height - extent) / 2;
        }

        Length titleTextX(Length extent) const { return titleMargin() + padding + extent; }

        Length titleTextWidth(
            Length width,
            int rightButtons,
            Length extent) const {
            const auto end = rightButtons > 0 ? rightTitleButtonX(width, rightButtons, extent) - padding
                                              : width - titleMargin();
            return std::max(Length{0}, end - titleTextX(extent));
        }
    };
}
