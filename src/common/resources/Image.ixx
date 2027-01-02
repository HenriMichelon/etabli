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

export module etabli.resources.image;

import std;
import vireo;
import etabli.resources.unique;

export namespace etabli {
    class Image : public UniqueResource {
    public:
        std::uint32_t getWidth() const { return texture->getWidth(); }
        std::uint32_t getHeight() const { return texture->getHeight(); }
        const std::shared_ptr<const vireo::Image> &getTexture() const { return texture; }

        Image(std::shared_ptr<const vireo::Image> texture) : texture{std::move(texture)} {
            if (!this->texture) {
                throw std::invalid_argument("Image requires a Vireo texture");
            }
        }

    private:
        std::shared_ptr<const vireo::Image> texture;
    };
}
