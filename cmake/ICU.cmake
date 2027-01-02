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

if(TARGET ICU::uc)
    return()
endif()

set(ICU_SOURCE_DIR "${icu_SOURCE_DIR}/source")
file(STRINGS "${ICU_SOURCE_DIR}/common/sources.txt" ICU_SOURCE_NAMES)
set(ICU_SOURCES "")
foreach(SOURCE_NAME IN LISTS ICU_SOURCE_NAMES)
    if(SOURCE_NAME MATCHES "\\.cpp$")
        list(APPEND ICU_SOURCES "${ICU_SOURCE_DIR}/common/${SOURCE_NAME}")
    endif()
endforeach()

file(STRINGS "${ICU_SOURCE_DIR}/common/unicode/uvernum.h" ICU_VERSION_LINE
    REGEX "^#define U_ICU_VERSION_MAJOR_NUM [0-9]+")
string(REGEX REPLACE ".* ([0-9]+)$" "\\1" ICU_VERSION_MAJOR "${ICU_VERSION_LINE}")
set(ICU_DATA_FILE "${ICU_SOURCE_DIR}/data/in/icudt${ICU_VERSION_MAJOR}l.dat")
if(CMAKE_CXX_BYTE_ORDER STREQUAL "BIG_ENDIAN")
    FetchContent_Declare(icu_big_endian_data
        URL https://github.com/unicode-org/icu/releases/download/release-78.3/icu4c-78.3-data-bin-b.zip
        URL_HASH SHA256=cb751fc5d46e218b6c71d69d9dea7ba98da937e2e41b662ad8313c9363d8b7e2
        DOWNLOAD_EXTRACT_TIMESTAMP TRUE)
    message(STATUS "Preparing ICU big-endian data with FetchContent")
    FetchContent_MakeAvailable(icu_big_endian_data)
    file(GLOB_RECURSE ICU_BIG_ENDIAN_FILES
        "${icu_big_endian_data_SOURCE_DIR}/icudt${ICU_VERSION_MAJOR}b.dat")
    list(LENGTH ICU_BIG_ENDIAN_FILES ICU_BIG_ENDIAN_COUNT)
    if(NOT ICU_BIG_ENDIAN_COUNT EQUAL 1)
        message(FATAL_ERROR "Expected one ICU big-endian data archive")
    endif()
    list(GET ICU_BIG_ENDIAN_FILES 0 ICU_DATA_FILE)
endif()
if(NOT EXISTS "${ICU_DATA_FILE}")
    message(FATAL_ERROR "The fetched ICU source archive must include ${ICU_DATA_FILE}")
endif()

set(ICU_DATA_SYMBOL "icudt${ICU_VERSION_MAJOR}_dat")
set(ICU_GENERATED_DIR "${icu_BINARY_DIR}/etabli-data")
file(MAKE_DIRECTORY "${ICU_GENERATED_DIR}")
if(MSVC)
    enable_language(ASM_MASM)
    if(CMAKE_SIZEOF_VOID_P EQUAL 4)
        set(ICU_DATA_SYMBOL "_${ICU_DATA_SYMBOL}")
    endif()
    set(ICU_DATA_SOURCE "${ICU_GENERATED_DIR}/ICUData.asm")
    add_custom_command(OUTPUT "${ICU_DATA_SOURCE}"
        COMMAND ${CMAKE_COMMAND} "-DINPUT=${ICU_DATA_FILE}"
            "-DOUTPUT=${ICU_DATA_SOURCE}" "-DSYMBOL=${ICU_DATA_SYMBOL}"
            "-DPOINTER_SIZE=${CMAKE_SIZEOF_VOID_P}"
            -P "${CMAKE_CURRENT_LIST_DIR}/ICUData.cmake"
        DEPENDS "${ICU_DATA_FILE}" "${CMAKE_CURRENT_LIST_DIR}/ICUData.cmake"
        COMMENT "Embedding ICU Unicode data" VERBATIM)
else()
    if(NOT CMAKE_ASM_COMPILER)
        set(CMAKE_ASM_COMPILER "${CMAKE_CXX_COMPILER}")
    endif()
    if(CMAKE_CXX_COMPILER_TARGET AND NOT CMAKE_ASM_COMPILER_TARGET)
        set(CMAKE_ASM_COMPILER_TARGET "${CMAKE_CXX_COMPILER_TARGET}")
    endif()
    enable_language(ASM)
    if(WIN32 AND CMAKE_SIZEOF_VOID_P EQUAL 4)
        set(ICU_DATA_SYMBOL "_${ICU_DATA_SYMBOL}")
    endif()
    set(ICU_DATA_SOURCE "${ICU_GENERATED_DIR}/ICUData.S")
    if(WIN32)
        set(ICU_DATA_SECTION ".section .rdata,\"dr\"")
    else()
        set(ICU_DATA_SECTION ".section .rodata")
    endif()
    set(ICU_DATA_ASSEMBLY "${ICU_DATA_SECTION}\n.p2align 4\n.globl ${ICU_DATA_SYMBOL}\n${ICU_DATA_SYMBOL}:\n.incbin \"${ICU_DATA_FILE}\"\n")
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        string(APPEND ICU_DATA_ASSEMBLY ".section .note.GNU-stack,\"\",@progbits\n")
    endif()
    file(CONFIGURE OUTPUT "${ICU_DATA_SOURCE}" CONTENT "${ICU_DATA_ASSEMBLY}" @ONLY)
    set_source_files_properties("${ICU_DATA_SOURCE}" PROPERTIES OBJECT_DEPENDS "${ICU_DATA_FILE}")
endif()

add_library(etabli_icu STATIC ${ICU_SOURCES} "${ICU_DATA_SOURCE}")
add_library(ICU::uc ALIAS etabli_icu)
set_target_properties(etabli_icu PROPERTIES
    CXX_STANDARD 17 CXX_STANDARD_REQUIRED ON CXX_SCAN_FOR_MODULES OFF
    POSITION_INDEPENDENT_CODE ON)
target_include_directories(etabli_icu SYSTEM PUBLIC "${ICU_SOURCE_DIR}/common")
target_compile_definitions(etabli_icu PUBLIC U_STATIC_IMPLEMENTATION PRIVATE U_COMMON_IMPLEMENTATION)
if(MSVC)
    set_target_properties(etabli_icu PROPERTIES
        MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
    target_compile_definitions(etabli_icu PRIVATE _CRT_SECURE_NO_WARNINGS)
    target_compile_options(etabli_icu PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:/utf-8>")
elseif(CMAKE_CXX_COMPILER_ID MATCHES "Clang" AND NOT WIN32)
    target_compile_options(etabli_icu PRIVATE "$<$<COMPILE_LANGUAGE:CXX>:-stdlib=libc++>")
    target_link_options(etabli_icu INTERFACE -stdlib=libc++)
endif()
if(WIN32)
    target_link_libraries(etabli_icu advapi32)
else()
    target_link_libraries(etabli_icu ${CMAKE_DL_LIBS})
endif()
