export module etabli.edit.sources.image_editor;

import std;
import etabli.resources.image;
import etabli.ui.core;

export namespace etabli::edit {
    class ImageEditor : public ui::Widget {
    public:
        ImageEditor(const std::filesystem::path &path);

        static bool supports(const std::filesystem::path &path);

    private:
        std::shared_ptr<const Image> bitmap;
    };
}
