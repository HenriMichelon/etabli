export module etabli.types;

export import std;

export namespace etabli {
    using int32 = std::int32_t;
    using uint32 = std::uint32_t;
    using unique_id = std::uint64_t;
    inline constexpr unique_id INVALID_ID = 0;
}
