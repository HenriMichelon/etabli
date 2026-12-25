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
