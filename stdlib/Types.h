/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_TYPES_H
#define COMS_TYPES_H

// MSVC on ARM64 defines _M_ARM64 but not __aarch64__ (gcc/clang define __aarch64__)
// cOMS only checks __aarch64__ -> map it once here (the first cOMS header that checks the architecture)
#if defined(_M_ARM64) && !defined(__aarch64__)
    #define __aarch64__ 1
#endif

#include <stddef.h>

// CONSTEXPR etc. (the file is also included without Stdlib.h, e.g. by the test framework)
#include "Defines.h"

#ifdef __aarch64__
    #ifdef _MSC_VER
        // MSVC has no arm_acle.h/arm_sve.h: the ACLE intrinsics (__crc32*, __yield, __dmb, ...) are part of intrin.h
        #include <intrin.h>
        #include <arm_neon.h>
    #else
        // arm_sve.h only with SVE (baseline ARMv8 has no SVE, gcc rejects the SVE types without it)
        #ifdef __ARM_FEATURE_SVE
            #include <arm_sve.h>
        #endif

        #include <arm_acle.h>
        #include <arm_neon.h>
    #endif
#else
    #if _WIN32
        #include <intrin.h>
    #elif __linux__
        #include <x86intrin.h>
        #include <x86gprintrin.h>
    #endif

    #include <immintrin.h>
    #include <xmmintrin.h>
#endif

#if defined(NO_STDLIB)
    typedef signed char int8;
    typedef signed short int16;
    typedef signed int int32;
    typedef signed long long int64;

    typedef unsigned char uint8;
    typedef unsigned short uint16;
    typedef unsigned int uint32;
    typedef unsigned long long uint64;
#else
    #include <stdint.h>

    typedef int8_t int8;
    typedef int16_t int16;
    typedef int32_t int32;
    typedef int64_t int64;

    typedef uint8_t uint8;
    typedef uint16_t uint16;
    typedef uint32_t uint32;
    typedef uint64_t uint64;
#endif

typedef unsigned int uint;

#if _WIN32
    typedef long long ssize_t;
#endif

typedef float f32;
typedef double f64;

typedef union {
    f32 f;
    uint32 u;
} f32_bits;

typedef union {
    f64 f;
    uint64 u;
} f64_bits;

typedef unsigned char byte;
// signed char, not char: char is unsigned on ARM (gcc/clang on Linux)
typedef signed char sbyte;

typedef uintptr_t umm;
typedef intptr_t smm;

// Careful, the sizeof(utf16) or sizeof(wchar_t) is different based on the platform
typedef wchar_t utf16;
typedef uint32 utf8;

struct v2_int8 {
    union {
        struct { int8 x, y; };
        struct { int8 width, height; };
        struct { int8 min, max; };

        int8 vec[2];
        int16 val;
    };
};

struct v2_uint8 {
    union {
        struct { uint8 x, y; };
        struct { uint8 width, height; };
        struct { uint8 min, max; };

        uint8 vec[2];
        uint16 val;
    };
};

struct v3_int8 {
    union {
        struct { int8 x, y, z; };
        struct { int8 r, g, b; };

        int8 vec[3];
    };
};

struct v4_int8 {
    union {
        struct { int8 x, y, z, w; };
        struct { int8 r, g, b, a; };

        int8 vec[4];
        int32 val;
    };
};

struct v3_byte {
    union {
        struct { byte x, y, z; };
        struct { byte r, g, b; };

        byte vec[3];
    };
};

struct v4_byte {
    union {
        struct { byte x, y, z, w; };
        struct { byte r, g, b, a; };

        byte vec[4];
        uint32 val;
    };
};

typedef v3_byte v3_uint8;
typedef v4_byte v4_uint8;

struct v2_int16 {
    union {
        struct { int16 x, y; };
        struct { int16 width, height; };
        struct { int16 min, max; };

        int16 vec[2];
        int32 val;;
    };
};

struct v2_uint16 {
    union {
        struct { uint16 x, y; };
        struct { uint16 width, height; };
        struct { uint16 min, max; };

        uint16 vec[2];
        uint32 val;;
    };
};

struct v4_int16 {
    union {
        struct {
            int16 x, y;

            union { int16 z, width; };
            union { int16 w, height; };
        };

        int16 vec[4];
    };
};

struct v4_uint16 {
    union {
        struct {
            uint16 x, y;

            union { uint16 z, width; };
            union { uint16 w, height; };
        };

        uint16 vec[4];
    };
};

struct v2_int32 {
    union {
        struct { int32 x, y; };
        struct { int32 width, height; };
        struct { int32 min, max; };

        int32 vec[2];
    };
};

struct v2_uint32 {
    union {
        struct { uint32 x, y; };
        struct { uint32 width, height; };
        struct { uint32 min, max; };

        uint32 vec[2];
    };
};

struct v3_int32 {
    union {
        struct { int32 x, y, z; };
        struct { int32 r, g, b; };

        int32 vec[3];
    };
};

struct v3_uint32 {
    union {
        struct { uint32 x, y, z; };
        struct { uint32 r, g, b; };

        uint32 vec[3];
    };
};

struct alignas(16) v4_int32 {
    union {
        struct {
            int32 x, y;

            union { int32 z, width; };
            union { int32 w, height; };
        };

        int32 vec[4];

        // Reference to a vec[4]: Of course this wastes memory
        const int32* ref;

        #if defined(__SSE4_2__)
            __m128i s_16;
        #endif
    };
};

struct alignas(16) v4_uint32 {
    union {
        struct {
            uint32 x, y;

            union { uint32 z, width; };
            union { uint32 w, height; };
        };

        uint32 vec[4];

        // Reference to a vec[4]: Of course this wastes memory
        const uint32* ref;

        #if defined(__SSE4_2__)
            __m128i s_16;
        #endif
    };
};

struct v2_int64 {
    union {
        struct { int64 x, y; };

        int64 vec[2];
    };
};

struct v3_int64 {
    union {
        struct { int64 x, y, z; };
        struct { int64 r, g, b; };

        int64 vec[3];
    };
};

struct v4_int64 {
    union {
        struct { int64 x, y, z, w; };

        int64 vec[4];

        // Reference to a vec[4]: Of course this wastes memory
        const int64* ref;

        #if defined(__AVX2__)
            __m256i s_16;
        #endif
    };
};

struct v2_f32 {
    union {
        struct { f32 x, y; };
        struct { f32 width, height; };
        struct { f32 min, max; };

        f32 vec[2];
    };
};

struct v3_f32 {
    union {
        struct { f32 x, y, z; };
        struct { f32 r, g, b; };
        struct { f32 pitch, yaw, roll; };
        struct { f32 u, v, w; };

        f32 vec[3];
    };
};

struct alignas(16) v4_f32 {
    union {
        struct {
            f32 x, y;
            union {
                struct { f32 z, w; };
                struct { f32 width, height; };
            };
        };
        struct { f32 x1, y1, x2, y2; };
        struct { f32 r, g, b, a; };

        f32 vec[4];

        // Reference to a vec[4]: Of course this wastes memory
        const f32* ref;

        #if defined(__SSE4_2__)
            __m128 s_16;
        #endif
    };
};
typedef v4_f32 quaternion;

struct v2_f64 {
    union {
        struct { f64 x; f64 y; };
        struct { f64 width, height; };
        struct { f64 min, max; };

        f64 vec[2];
    };
};

struct v3_f64 {
    union {
        struct { f64 x, y, z; };
        struct { f64 r, g, b; };
        struct { f64 pitch, yaw, roll; };
        struct { f64 u, v, w; };

        f64 vec[3];
    };
};

struct alignas(64) v16_f32 {
    union {
        v4_f32 rows[4];
        f32 vec[16];
        f32 mat[4][4];

        // Reference to a vec[16]: Of course this wastes memory
        const f32* ref;

        #if defined(__SSE4_2__)
            __m128 s_16[4];
        #endif

        #if defined(__AVX2__)
            __m256 s_32[2];
        #endif

        #if defined(__AVX512F__)
            __m512 s_64;
        #endif
    };
};

struct v4_f64 {
    union {
        struct {
            f64 x, y;
            union {
                struct { f64 z, w; };
                struct { f64 width, height; };
            };
        };
        struct { f64 x1, y1, x2, y2; };
        struct { f64 r, g, b, a; };

        f64 vec[4];

        #if defined(__AVX2__)
            __m256d s_16;
        #endif
    };
};

// @todo We cannot use FORCE_INLINE because CompilerUtils depends on this file -> circular dependency
CONSTEXPR inline v2_f32 to_v2_f32(const v2_int32& vec) { return {(f32) vec.x, (f32) vec.y}; }
CONSTEXPR inline v3_f32 to_v3_f32(const v3_int32& vec) { return {(f32) vec.x, (f32) vec.y, (f32) vec.z}; }
CONSTEXPR inline v4_f32 to_v4_f32(const v4_int32& vec) { return {(f32) vec.x, (f32) vec.y, (f32) vec.z, (f32) vec.w}; }

CONSTEXPR inline v2_int32 to_v2_int32(const v2_f32& vec) { return {(int32) vec.x, (int32) vec.y}; }
CONSTEXPR inline v3_int32 to_v3_int32(const v3_f32& vec) { return {(int32) vec.x, (int32) vec.y, (int32) vec.z}; }
CONSTEXPR inline v4_int32 to_v4_int32(const v4_f32& vec) { return {(int32) vec.x, (int32) vec.y, (int32) vec.z, (int32) vec.w}; }

template<typename T, size_t N>
struct Array {
    T data[N];

    // Accessor for convenience
    constexpr T& operator[](size_t i) { return data[i]; }
    constexpr const T& operator[](size_t i) const { return data[i]; }

    // Get raw pointer (useful for C APIs)
    constexpr T* elements() { return data; }
    constexpr const T* elements() const { return data; }
};

// Data type helpers
// We sometimes need to store data types in binary files or as some kind of descriptor for a byte array,
// whenever we want to dynamically handle data types
enum DataType : byte {
    DATA_TYPE_VOID,

    DATA_TYPE_BOOL,

    DATA_TYPE_INT8,
    DATA_TYPE_INT16,
    DATA_TYPE_INT32,
    DATA_TYPE_INT64,

    DATA_TYPE_UINT8,
    DATA_TYPE_UINT16,
    DATA_TYPE_UINT32,
    DATA_TYPE_UINT64,

    DATA_TYPE_F32,
    DATA_TYPE_F64,

    DATA_TYPE_BOOL_ARRAY,

    DATA_TYPE_INT8_ARRAY,
    DATA_TYPE_INT16_ARRAY,
    DATA_TYPE_INT32_ARRAY,
    DATA_TYPE_INT64_ARRAY,

    DATA_TYPE_UINT8_ARRAY,
    DATA_TYPE_UINT16_ARRAY,
    DATA_TYPE_UINT32_ARRAY,
    DATA_TYPE_UINT64_ARRAY,

    DATA_TYPE_F32_ARRAY,
    DATA_TYPE_F64_ARRAY,

    DATA_TYPE_CHAR,
    DATA_TYPE_CHAR_STR,
    DATA_TYPE_WCHAR_STR,

    DATA_TYPE_BYTE_ARRAY,

    DATA_TYPE_V2_INT16,
    DATA_TYPE_V2_UINT16,

    DATA_TYPE_V2_INT32,
    DATA_TYPE_V3_INT32,
    DATA_TYPE_V4_INT32,

    DATA_TYPE_V2_F32,
    DATA_TYPE_V3_F32,
    DATA_TYPE_V4_F32,

    DATA_TYPE_V2_INT32_ARRAY,
    DATA_TYPE_V3_INT32_ARRAY,
    DATA_TYPE_V4_INT32_ARRAY,

    DATA_TYPE_V2_F32_ARRAY,
    DATA_TYPE_V3_F32_ARRAY,
    DATA_TYPE_V4_F32_ARRAY,

    DATA_TYPE_STRUCT,
};

#if defined(NO_STDLIB) && NO_STDLIB
    struct timespec
    {
        time_t tv_sec;  // Seconds - >= 0
        long tv_nsec; // Nanoseconds - [0, 999999999]
    };
    #define _CRT_NO_TIME_T 1
#endif

// Constexpr helper types because constexpr is dogshit
template <unsigned N>
struct constexpr_str {
    char data[N]{};
};

#endif