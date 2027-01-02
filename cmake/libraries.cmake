# GNU LGPL v3 with AI Restrictions
# Copyright (c) 2026-present, Henri Michelon
#
# This software is licensed under the GNU Lesser General Public
# License version 3 (LGPL v3), with additional restrictions
# prohibiting its use for training or improving artificial
# intelligence and machine learning systems.
#
# Commercial use, modification, and redistribution are permitted,
# subject to the terms and conditions of the license.
#
# This software is provided "AS IS", without warranty of any kind.
#
# See the LICENSE file at the root of this repository for
# the complete license terms and conditions.

if(POLICY CMP0170)
    cmake_policy(SET CMP0170 NEW)
endif()
include(FetchContent)

FetchContent_Declare(nlohmann_json
        GIT_REPOSITORY https://github.com/nlohmann/json.git
        GIT_TAG v3.11.3
        GIT_SHALLOW TRUE
        ${ETABLI_BUNDLED_LIBRARY_OPTIONS})
set(JSON_BuildTests OFF CACHE BOOL "" FORCE)
set(JSON_Install OFF CACHE BOOL "" FORCE)

FetchContent_Declare(harfbuzz
        GIT_REPOSITORY https://github.com/harfbuzz/harfbuzz.git
        GIT_TAG 14.2.1
        GIT_SHALLOW TRUE
        ${ETABLI_BUNDLED_LIBRARY_OPTIONS})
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
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        ${ETABLI_BUNDLED_LIBRARY_OPTIONS})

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
    ${ETABLI_BUNDLED_LIBRARY_OPTIONS}
)
block()
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
    set(ENABLE_PROGRAMS OFF)
    set(ENABLE_TESTING OFF)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
    FetchContent_MakeAvailable(mbedtls)
endblock()

FetchContent_Declare(curl
    URL https://curl.se/download/curl-8.17.0.tar.xz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    ${ETABLI_BUNDLED_LIBRARY_OPTIONS}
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
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
    FetchContent_MakeAvailable(curl)
endblock()

FetchContent_Declare(miniz
    URL https://github.com/richgel999/miniz/archive/refs/tags/3.0.2.tar.gz
    DOWNLOAD_EXTRACT_TIMESTAMP TRUE
    ${ETABLI_BUNDLED_LIBRARY_OPTIONS}
)
block()
    set(CMAKE_POLICY_DEFAULT_CMP0077 NEW)
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
    set(BUILD_EXAMPLES OFF)
    if(MSVC)
        set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    endif()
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

function(add_etabli_sqlite application_target)
    FetchContent_Declare(etabli_sqlite
            URL https://sqlite.org/2026/sqlite-amalgamation-3550000.zip
            URL_HASH SHA3_256=d1ae05ff834bde94ce8d795034d3727ea12fae09711b96703539ba580b824214
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
            ${ETABLI_BUNDLED_LIBRARY_OPTIONS})
    FetchContent_MakeAvailable(etabli_sqlite)
    add_library(etabli_sqlite STATIC "${etabli_sqlite_SOURCE_DIR}/sqlite3.c")
    target_include_directories(etabli_sqlite SYSTEM PUBLIC "${etabli_sqlite_SOURCE_DIR}")
    target_compile_definitions(etabli_sqlite PRIVATE SQLITE_OMIT_LOAD_EXTENSION)
    if(MSVC)
        get_target_property(etabli_msvc_runtime "${application_target}" MSVC_RUNTIME_LIBRARY)
        set_target_properties(etabli_sqlite PROPERTIES MSVC_RUNTIME_LIBRARY "${etabli_msvc_runtime}")
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        find_package(Threads REQUIRED)
        target_link_libraries(etabli_sqlite PRIVATE Threads::Threads)
    endif()
endfunction()

function(check_libpng)
    if(TARGET PNG::PNG)
        return()
    endif()
    find_package(PNG QUIET)
    if(TARGET PNG::PNG)
        return()
    endif()

    set(CMAKE_POSITION_INDEPENDENT_CODE ON)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    find_package(ZLIB QUIET)
    if(NOT TARGET ZLIB::ZLIB)
        set(ZLIB_BUILD_EXAMPLES OFF CACHE BOOL "Build zlib examples" FORCE)
        FetchContent_Declare(etabli_zlib
            URL https://github.com/madler/zlib/archive/refs/tags/v1.3.1.tar.gz
            URL_HASH SHA256=17e88863f3600672ab49182f217281b6fc4d3c762bde361935e436a95214d05c
            DOWNLOAD_EXTRACT_TIMESTAMP TRUE
            ${ETABLI_BUNDLED_LIBRARY_OPTIONS}
        )
        FetchContent_MakeAvailable(etabli_zlib)
        add_library(ZLIB::ZLIB ALIAS zlibstatic)
        set(PNG_BUILD_ZLIB ON CACHE BOOL "Use the bundled zlib target" FORCE)
    else()
        set(PNG_BUILD_ZLIB OFF CACHE BOOL "Use the installed zlib" FORCE)
    endif()
    set(PNG_SHARED OFF CACHE BOOL "Build shared libpng" FORCE)
    set(PNG_STATIC ON CACHE BOOL "Build static libpng" FORCE)
    set(PNG_TESTS OFF CACHE BOOL "Build libpng tests" FORCE)
    set(PNG_TOOLS OFF CACHE BOOL "Build libpng tools" FORCE)
    set(PNG_FRAMEWORK OFF CACHE BOOL "Build libpng framework" FORCE)
    set(SKIP_INSTALL_ALL ON)
    FetchContent_Declare(libpng
        URL https://github.com/pnggroup/libpng/archive/refs/tags/v1.6.44.tar.gz
        URL_HASH SHA256=0ef5b633d0c65f780c4fced27ff832998e71478c13b45dfb6e94f23a82f64f7c
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        ${ETABLI_BUNDLED_LIBRARY_OPTIONS}
    )
    FetchContent_MakeAvailable(libpng)
    add_library(PNG::PNG ALIAS png_static)
endfunction()

function(check_libjpeg)
    if(TARGET JPEG::JPEG)
        return()
    endif()
    find_package(JPEG QUIET)
    if(TARGET JPEG::JPEG)
        return()
    endif()

    # libjpeg-turbo requires a standalone CMake build.
    include(ExternalProject)
    set(jpeg_prefix "${CMAKE_CURRENT_BINARY_DIR}/_deps/libjpeg-turbo")
    set(jpeg_source_dir "${jpeg_prefix}/src/libjpeg-turbo")
    set(jpeg_binary_dir "${jpeg_prefix}/build")
    if(MSVC OR CMAKE_C_SIMULATE_ID STREQUAL "MSVC")
        set(jpeg_archive "jpeg-static.lib")
    else()
        set(jpeg_archive "${CMAKE_STATIC_LIBRARY_PREFIX}jpeg${CMAKE_STATIC_LIBRARY_SUFFIX}")
    endif()
    get_property(jpeg_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
    if(jpeg_multi_config)
        set(jpeg_library "${jpeg_binary_dir}/$<CONFIG>/${jpeg_archive}")
    else()
        set(jpeg_library "${jpeg_binary_dir}/${jpeg_archive}")
    endif()

    set(jpeg_cmake_args
        "-DCMAKE_C_COMPILER:FILEPATH=${CMAKE_C_COMPILER}"
        "-DCMAKE_BUILD_TYPE:STRING=${CMAKE_BUILD_TYPE}"
        "-DCMAKE_INSTALL_PREFIX:PATH=<INSTALL_DIR>"
        -DENABLE_SHARED:BOOL=OFF
        -DENABLE_STATIC:BOOL=ON
        -DWITH_TOOLS:BOOL=OFF
        -DWITH_TURBOJPEG:BOOL=OFF
        -DWITH_CRT_DLL:BOOL=OFF
    )
    if(CMAKE_TOOLCHAIN_FILE)
        list(APPEND jpeg_cmake_args "-DCMAKE_TOOLCHAIN_FILE:FILEPATH=${CMAKE_TOOLCHAIN_FILE}")
    endif()
    ExternalProject_Add(etabli_libjpeg
        PREFIX "${jpeg_prefix}"
        SOURCE_DIR "${jpeg_source_dir}"
        BINARY_DIR "${jpeg_binary_dir}"
        URL https://github.com/libjpeg-turbo/libjpeg-turbo/releases/download/3.2.0/libjpeg-turbo-3.2.0.tar.gz
        URL_HASH SHA256=6f30092cef9fb839779646608f4ee14ae3cbac989c47fa05e841b0841f09878e
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE
        CMAKE_ARGS ${jpeg_cmake_args}
        BUILD_BYPRODUCTS "${jpeg_library}"
        INSTALL_COMMAND ""
    )

    # CMake validates imported include directories before the download runs.
    file(MAKE_DIRECTORY "${jpeg_source_dir}/src" "${jpeg_binary_dir}")
    add_library(JPEG::JPEG STATIC IMPORTED)
    add_dependencies(JPEG::JPEG etabli_libjpeg)
    set_target_properties(JPEG::JPEG PROPERTIES
        INTERFACE_INCLUDE_DIRECTORIES "${jpeg_source_dir}/src;${jpeg_binary_dir}")
    if(jpeg_multi_config)
        foreach(config IN LISTS CMAKE_CONFIGURATION_TYPES)
            string(TOUPPER "${config}" config_upper)
            set_property(TARGET JPEG::JPEG PROPERTY "IMPORTED_LOCATION_${config_upper}"
                "${jpeg_binary_dir}/${config}/${jpeg_archive}")
        endforeach()
    else()
        set_property(TARGET JPEG::JPEG PROPERTY IMPORTED_LOCATION "${jpeg_library}")
    endif()
endfunction()
