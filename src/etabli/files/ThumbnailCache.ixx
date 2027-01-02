export module etabli.app.thumbnail_cache;

import std;
import etabli.resources.image;
import etabli.resources.image_decode;

export namespace etabli {
    class ThumbnailCache {
    public:
        ThumbnailCache();

        ~ThumbnailCache();
        void clean(const std::filesystem::path &path);
        std::shared_ptr<const Image> get(
            const std::filesystem::path &path,
            std::uintmax_t size,
            std::filesystem::file_time_type modified);

    private:
        struct Entry {
            std::filesystem::path path;
            std::uintmax_t size;
            std::filesystem::file_time_type modified;
            std::promise<DecodedImage> result{};
            std::future<DecodedImage> pending{result.get_future()};
            std::shared_ptr<const Image> image;
        };

        std::list<std::shared_ptr<Entry>> recent;
        std::map<std::filesystem::path, decltype(recent)::iterator> entries;
        std::mutex mutex;
        std::condition_variable_any wake;
        std::deque<std::weak_ptr<Entry>> jobs;
        std::set<std::filesystem::path> cleanup;
        std::jthread worker;

        void run(std::stop_token stop);
    };
}
