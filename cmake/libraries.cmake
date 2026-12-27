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

FetchContent_Declare(mbedtls
    URL https://github.com/Mbed-TLS/mbedtls/releases/download/mbedtls-3.6.5/mbedtls-3.6.5.tar.bz2
    URL_HASH SHA256=4a11f1777bb95bf4ad96721cac945a26e04bf19f57d905f241fe77ebeddf46d8
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
block()
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
    set(ENABLE_PROGRAMS OFF)
    set(ENABLE_TESTING OFF)
    FetchContent_MakeAvailable(mbedtls)
endblock()

FetchContent_Declare(curl
    URL https://curl.se/download/curl-8.17.0.tar.xz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
block()
    FetchContent_GetProperties(mbedtls)
    set(MbedTLS_DIR "${CMAKE_BINARY_DIR}/generated/mbedtls")
    set(CMAKE_FIND_PACKAGE_PREFER_CONFIG TRUE)
    file(CONFIGURE OUTPUT "${MbedTLS_DIR}/mbedtls-config.cmake"
        CONTENT "set(MBEDTLS_VERSION 3.6.5)
set(MBEDTLS_INCLUDE_DIRS \"@mbedtls_SOURCE_DIR@/include\")
set(MBEDTLS_LIBRARIES MbedTLS::mbedtls MbedTLS::mbedx509 MbedTLS::mbedcrypto)
"
        @ONLY
    )
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
    set(CMAKE_POLICY_DEFAULT_CMP0126 NEW)
    set(BUILD_CURL_EXE OFF)
    set(BUILD_TESTING OFF)
    set(BUILD_SHARED_LIBS OFF)
    set(BUILD_STATIC_LIBS ON)
    set(CURL_DISABLE_INSTALL ON)
    set(CURL_ENABLE_EXPORT_TARGET OFF)
    set(HTTP_ONLY ON)
    set(CURL_USE_OPENSSL OFF)
    if(WIN32)
        set(CURL_USE_SCHANNEL ON)
        set(CURL_USE_MBEDTLS OFF)
    else()
        set(CURL_USE_MBEDTLS ON)
    endif()
    set(HAVE_MBEDTLS_DES_CRYPT_ECB ON)
    set(CURL_USE_LIBPSL OFF)
    FetchContent_MakeAvailable(curl)
endblock()

FetchContent_Declare(miniz
    URL https://github.com/richgel999/miniz/archive/refs/tags/3.0.2.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
)
block()
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
    set(BUILD_EXAMPLES OFF)
    FetchContent_MakeAvailable(miniz)
endblock()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    FetchContent_Declare(xz
        URL https://github.com/tukaani-project/xz/archive/refs/tags/v5.8.2.tar.gz
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        EXCLUDE_FROM_ALL
    )
    block()
        set(BUILD_SHARED_LIBS OFF)
        set(BUILD_TESTING OFF)
        FetchContent_MakeAvailable(xz)
        target_include_directories(liblzma INTERFACE "$<BUILD_INTERFACE:${xz_SOURCE_DIR}/src/liblzma/api>")
    endblock()
endif()
