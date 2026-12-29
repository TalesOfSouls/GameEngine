/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_STDLIB_DEFINES_H
#define COMS_STDLIB_DEFINES_H

#if __linux__
    #include <linux/limits.h>
    #define PATH_MAX_LENGTH PATH_MAX
#elif _WIN32
    #include <stddef.h>
    #define PATH_MAX_LENGTH MAX_PATH
#else
    #define PATH_MAX_LENGTH 255
#endif

#if !defined(OMS_LITTLE_ENDIAN) && (_WIN32 || __LITTLE_ENDIAN__ || (defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__))
    #define OMS_LITTLE_ENDIAN 1
#elif !defined(OMS_LITTLE_ENDIAN)
    #define OMS_LITTLE_ENDIAN 0
#endif

#ifndef ASSUMED_CACHE_LINE_SIZE
    // In some places it is not really feasible to use runtime cache line size
    // By using this macro we can at least define a semi sensible value,
    // which we can modify during compilation for different platforms
    // WARNING: Depending on the CPU you may have to use 2x cache line size to avoid false sharing
    //          Some CPUs read multiple lines
    #define ASSUMED_CACHE_LINE_SIZE 64
#endif

#ifndef ASSUMED_CACHE_PAGE_SIZE
    // In some places it is not really feasible to use runtime page size
    // By using this macro we can at least define a semi sensible value,
    // which we can modify during compilation for different platforms
    #define ASSUMED_CACHE_PAGE_SIZE 4096
#endif

#define SIMD_ALIGN_512 64
#define SIMD_ALIGN_256 32
#define SIMD_ALIGN_128 16

#define NETWORK_IPV4_MTU 576
#define NETWORK_IPV6_MTU 1280

// PI
#define OMS_PI_F32 3.14159265358979323846f
#define OMS_PI_OVER_TWO_F32 (OMS_PI_F32 / 2.0f)
#define OMS_PI_OVER_FOUR_F32 (OMS_PI_F32 / 4.0f)
#define OMS_TWO_PI_F32 (2.0f * OMS_PI_F32)
#define OMS_TAU_F32 OMS_TWO_PI_F32
#define OMS_INV_SQRT_2_F32 0.70710678118654752440f

#define OMS_PI_F64 3.14159265358979323846
#define OMS_PI_OVER_TWO_F64 (OMS_PI_F64 / 2.0)
#define OMS_PI_OVER_FOUR_F64 (OMS_PI_F64 / 4.0)
#define OMS_TWO_PI_F64 (2.0 * OMS_PI_F64)
#define OMS_TAU_F64 OMS_TWO_PI_F64
#define OMS_INV_SQRT_2_F64 0.70710678118654752440

#define FLOAT_CAST_EPS 0.001953125f

#define SQRT_2F 1.4142135623730950488016887242097f

// Modulo function when b is a power of 2
#define MODULO_2(a, b) ((a) & ((b) - 1))

#define KILOBYTE 1024
#define MEGABYTE 1048576
#define GIGABYTE 1073741824ULL

#define MAX_BYTE 0xFF
#define MAX_UINT8 0xFF
#define MAX_UINT16 0xFFFF
#define MAX_UINT32 0xFFFFFFFF
#define MAX_UINT64 0xFFFFFFFFFFFFFFFFULL

#define MAX_CHAR 0x7F
#define MAX_INT8 0x7F
#define MAX_INT16 0x7FFF
#define MAX_INT32 0x7FFFFFFF
#define MAX_INT64 0x7FFFFFFFFFFFFFFF

#define MIN_CHAR 0x80
#define MIN_INT8 0x80
#define MIN_INT16 0x8000
#define MIN_INT32 0x80000000
#define MIN_INT64 0x8000000000000000LL

#define MIN_MILLI 60000
#define SEC_MILLI 1000
#define MIN_MICRO 60000000
#define SEC_MICRO 1000000
#define MILLI_MICRO 1000
#define HOUR_SEC 3600

#define KHZ 1000
#define MHZ 1000000
#define GHZ 1000000000ULL

#define FLOAT32_SIGN_MASK 0x80000000
#define FLOAT64_SIGN_MASK 0x8000000000000000

#define OMS_EPSILON_F32 1.19209290e-07f
#define OMS_EPSILON_F64 2.2204460492503131e-16

/**
 * Some implementations should support 32 bit and 64 bit.
 * For this reason we need types that are universal.
 * And who knows, maybe we will get to 128 bits as default integer sizes.
 */
// 64 bit: Windows x64/ARM64 (_WIN64), x86_64, AArch64 (Linux doesn't define _WIN64 -> needs its own check), ppc64
// + any other 64 bit target of gcc/clang (pointer size)
#if defined(_WIN64) || defined(__x86_64__) || defined(__aarch64__) || defined(_M_ARM64) || defined(__ppc64__)     || (defined(__SIZEOF_POINTER__) && __SIZEOF_POINTER__ == 8)
    #define OMS_UINT_MAX 0xFFFFFFFFFFFFFFFFULL
    #define OMS_UINT_ONE 1ULL

    #define ENV_64 1
#else
    #define OMS_UINT_MAX 0xFFFFFFFFU
    #define OMS_UINT_ONE 1U

    #define ENV_32 1
#endif

// This is of course CPU dependent but we need a reasonable default value
#define CACHE_PAGE_SIZE 4096
#define CACHE_L1_SIZE 32768
#define CACHE_L2_SIZE 262144
#define CACHE_L3_SIZE 4194304

// Compiler macros/flags defaults
#ifndef CPP_VERSION
    #define CPP_VERSION 25
#endif

#if !defined(DEBUG_STRICT)
    #define DEBUG_STRICT 0
#elif defined(DEBUG_STRICT) && DEBUG_STRICT
    #ifndef DEBUG
        #define DEBUG 1
    #endif
#endif

#ifndef DEBUG
    #define DEBUG 0
#endif

#if defined(DEBUG) && DEBUG
    #define NO_EXCEPT
#else
    #define NO_EXCEPT noexcept
#endif

#ifndef INTERNAL
    #define INTERNAL 0
#endif

#ifndef RELEASE
    #define RELEASE 0
#endif

#ifndef DEBUG
    #define DEBUG 0
#endif

#ifndef DIRECTX_12
    #define DIRECTX_12 0
#endif

#ifndef DIRECTX_11
    #define DIRECTX_11 0
#endif

#if (defined(DIRECTX_11) && DIRECTX_11) || (defined(DIRECTX_12) && DIRECTX_12)
    #ifdef DIRECTX
        #undef DIRECTX
    #endif
    #define DIRECTX 1
#endif

#ifndef OPENGL
    #define OPENGL 0
#endif

#ifndef VULKAN
    #define VULKAN 0
#endif

#ifndef SOFTWARE
    #define SOFTWARE 0
#endif

#ifndef EPIC_GAMES
    #define EPIC_GAMES 0
#endif

#ifndef PLAYSTATION_STORE
    #define PLAYSTATION_STORE 0
#endif

#ifndef MICROSOFT_STORE
    #define MICROSOFT_STORE 0
#endif

#ifndef DIRECT_SOUND
    #define DIRECT_SOUND 0
#endif

#ifndef XAUDIO2
    #define XAUDIO2 0
#endif

#ifndef WASAPI
    #define WASAPI 0
#endif

#ifndef COMS_IMPLICIT_LINKING
    #define COMS_IMPLICIT_LINKING 0
#endif

#if !defined(CPP_VERSION) || CPP_VERSION >= 20
    #define LIKELY [[likely]]
    #define UNLIKELY [[unlikely]]
    #define MAYBE_UNUSED [[maybe_unused]]

    #define INITIALIZER

    #define PSEUDO_USE(a) ((void) (a))
#else
    #define LIKELY
    #define UNLIKELY
    #define MAYBE_UNUSED

    // This is stupid but CONSTEXPR variables in c++17 must be initialized
    #define INITIALIZER ={}

    // In c++17 we have to simulate a pseudo variable use since maybe_unused doesn't exist
    // Otherwise the compiler will complain about a unused variable
    #define PSEUDO_USE(a) ((void) (a))
#endif

#if !defined(CPP_VERSION) || CPP_VERSION >= 17
    #define FALLTHROUGH [[fallthrough]]
    #define IF_CONSTEXPR(cond) if constexpr (cond)
    #define CONSTEXPR constexpr
    #define CONSTEVAL consteval
    #define CONSTINIT constinit
#else
    #define FALLTHROUGH
    #define CONSTEXPR
    #define CONSTEVAL
    #define CONSTINIT
#endif

/**
 * Constexpr should be possible but someone somewhere messed up.
 * Either the constexpr implementation was bad or the referenced functions inside are not supported
 * We use this comment to highlight and potentially improve our code once the underlying third party issues are resolved
 * IFF they ever get resolved.
 */
#define CONSTEXPR_DOGSHIT

#endif