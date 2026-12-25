if(POLICY CMP0170)
    cmake_policy(SET CMP0170 NEW)
endif()
include(FetchContent)

FetchContent_Declare(nlohmann_json
        GIT_REPOSITORY https://github.com/nlohmann/json.git
        GIT_TAG v3.11.3
        GIT_SHALLOW TRUE)
set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
set(JSON_Install OFF CACHE BOOL "" FORCE)

FetchContent_Declare(harfbuzz
        GIT_REPOSITORY https://github.com/harfbuzz/harfbuzz.git
        GIT_TAG 14.2.1
        GIT_SHALLOW TRUE)
set(HB_HAVE_FREETYPE OFF CACHE BOOL "" FORCE)
set(HB_HAVE_CORETEXT OFF CACHE BOOL "" FORCE)
set(HB_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(HB_BUILD_DOCS OFF CACHE BOOL "" FORCE)
set(HB_BUILD_SUBSET OFF CACHE BOOL "" FORCE)
set(HB_BUILD_RASTER OFF CACHE BOOL "" FORCE)
set(HB_BUILD_VECTOR OFF CACHE BOOL "" FORCE)
set(HB_BUILD_GPU OFF CACHE BOOL "" FORCE)

FetchContent_Declare(icu
        URL https://github.com/unicode-org/icu/releases/download/release-78.3/icu4c-78.3-sources.tgz
        URL_HASH SHA256=3a2e7a47604ba702f345878308e6fefeca612ee895cf4a5f222e7955fabfe0c0
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)

message(STATUS "Preparing nlohmann/json with FetchContent")
FetchContent_MakeAvailable(nlohmann_json)
message(STATUS "Preparing HarfBuzz with FetchContent")
FetchContent_MakeAvailable(harfbuzz)
message(STATUS "Preparing ICU with FetchContent")
FetchContent_MakeAvailable(icu)
if(MSVC)
    set_target_properties(harfbuzz PROPERTIES
            MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()
include("${CMAKE_CURRENT_LIST_DIR}/ICU.cmake")
