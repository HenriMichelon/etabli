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

module etabli.ui.icon_svg;

namespace etabli::ui {

    std::map<std::tuple<std::string, float, float, SVGBounds>, std::shared_ptr<SVG>> IconSVG::cache;
    std::mutex IconSVG::cacheMutex;

    IconSVG::IconSVG() : Icon{ICONSVG} {}

    IconSVG::IconSVG(
        const std::string &uri,
        const float strokeWidth,
        const float tolerance,
        const SVGBounds bounds)
        : Icon{ICONSVG} {
        setSVG(uri, strokeWidth, tolerance, bounds);
    }

    IconSVG::IconSVG(const std::shared_ptr<SVG> &svg) : Icon{ICONSVG} { setSVG(svg); }

    void IconSVG::setSVG(
        const std::string &uri,
        const float strokeWidth,
        const float tolerance,
        const SVGBounds bounds) {
        setSVG(load(uri, strokeWidth, tolerance, bounds));
    }

    void IconSVG::setSVG(const std::shared_ptr<SVG> &svg) {
        if (this->svg == svg) {
            return;
        }
        this->svg = svg;
        refresh();
    }

    float IconSVG::getSourceRatio() const { return (svg && !svg->isEmpty()) ? svg->getAspectRatio() : 0.0f; }

    std::shared_ptr<SVG> IconSVG::load(
        const std::string &uri,
        const float strokeWidth,
        const float tolerance,
        const SVGBounds bounds) {
        auto key = std::tuple{uri, strokeWidth, tolerance, bounds};
        auto lock = std::lock_guard(cacheMutex);
        const auto it = cache.find(key);
        if (it != cache.end()) {
            return it->second;
        }
        return cache.emplace(std::move(key), std::make_shared<SVG>(SVG::load(uri, bounds, strokeWidth, tolerance)))
            .first->second;
    }

    void IconSVG::clearCache() {
        auto lock = std::lock_guard(cacheMutex);
        cache.clear();
    }

}
