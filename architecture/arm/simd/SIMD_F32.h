/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ARCHITECTURE_ARM_SIMD_F32_H
#define COMS_ARCHITECTURE_ARM_SIMD_F32_H

// No SVE wrapper type: the SVE types have no compile time size -> they can't be members of a struct
#ifdef __ARM_NEON
    #include "SIMD_F32_NEON.h"
#endif

#endif
