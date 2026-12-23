/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ARCHITECTURE_CPU_INFO_C
#define COMS_ARCHITECTURE_CPU_INFO_C

#include "CpuInfo.h"
#include "Intrinsics.h"

#ifdef __aarch64__
    #include "arm/CpuInfo.cpp"
#else
    #include "x86/CpuInfo.cpp"
#endif

/**
 * SIMD step size (f32 lanes) to use at runtime
 *
 * Some systems/ABIs (win32) support picking different SIMD capabilities at runtime.
 * On other systems we handle this at compile time. This means all the SIMD code is usually written in a way
 * that supports runtime paths (if possible) or compiletime paths (if not possible).
 *
 * @param uint64 cpu_features Cpu information from cpu_info_features()
 *
 * @return int32 16 (AVX512), 8 (AVX2), 4 (SSE4.2/NEON), SVE width or 1, limited to what the program was compiled with
 */
inline
int32 cpu_info_simd_step_size(uint64 cpu_features) NO_EXCEPT
{
    int32 step_size;
    if (cpu_features & CPU_FEATURE_AVX512F) {
        step_size = 16;
    } else if (cpu_features & CPU_FEATURE_AVX2) {
        step_size = 8;
    } else if (cpu_features & CPU_FEATURE_SSE42) {
        step_size = 4;
    } else if (cpu_features & CPU_FEATURE_SVE_ARM) {
        step_size = (int32) svcntw();
    } else if (cpu_features & (CPU_FEATURE_ASIMD_ARM | CPU_FEATURE_NEON_ARM)) {
        // 128 bit = 4 f32 (always available on aarch64)
        step_size = 4;
    } else {
        step_size = 1;
    }

    // Protection in case we don't compile with SIMD capabilities even if the CPU supports it
    return SIMD_MAX_STEP_SIZE(step_size);
}

#endif