/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_MATH_MATRIX_FLOAT32_H
#define COMS_MATH_MATRIX_FLOAT32_H

#include <math.h>
#include "../../stdlib/Stdlib.h"

// Matrix layout convention (engine wide): COLUMN MAJOR
//      element (row r, column c) = matrix[c * 4 + r], the translation is in [12], [13], [14]
//      same layout as OpenGL/GLSL, HLSL (default packing), Vulkan and glTF -> upload without transpose
//      vectors are column vectors: result = M * v, mat4mat4_mult(a, b) = a * b (b is applied first)
// The *_row_major functions are kept for row major data (element (r, c) = matrix[r * 4 + c])
// Layout independent: identity, scale, transpose, inverse, load

// Pass-by-value is faster in most cases
// Why? Because the code most likely gets inlined and we then avoid the dereference.

// @todo implement m3x3_f32* and m4x4_f32* functions in addition to the already existing f32* matrix functions

template<typename T>
FORCE_INLINE
auto vec2_sum(const T* const vec) NO_EXCEPT -> decltype(vec->x)
{
    return vec->x + vec->y;
}

template<typename T>
FORCE_INLINE
auto vec2_sum(T vec) NO_EXCEPT -> decltype(vec.x)
{
    return vec.x + vec.y;
}

template<typename T>
FORCE_INLINE
void vec2_add(T* const __restrict vec, const T* const __restrict a, const T* const __restrict b) NO_EXCEPT
{
    vec->x = a->x + b->x;
    vec->y = a->y + b->y;
}

FORCE_INLINE
v2_f32 operator+(v2_f32 a, v2_f32 b) NO_EXCEPT
{
    return {a.x + b.x, a.y + b.y};
}

template<typename T>
CONSTEXPR FORCE_INLINE
T vec2_add(T a, T b) NO_EXCEPT
{
    return {a.x + b.x, a.y + b.y};
}

template<typename T>
FORCE_INLINE
void vec2_add(T* const __restrict vec, const T* const __restrict b) NO_EXCEPT
{
    vec->x += b->x;
    vec->y += b->y;
}

template<typename T>
FORCE_INLINE
void vec2_sub(T* const __restrict vec, const T* const __restrict a, const T* const __restrict b) NO_EXCEPT
{
    vec->x = a->x - b->x;
    vec->y = a->y - b->y;
}

template<typename T>
CONSTEXPR FORCE_INLINE
T vec2_sub(T a, T b) NO_EXCEPT
{
    return {a.x - b.x, a.y - b.y};
}

FORCE_INLINE
v2_f32 operator-(v2_f32 a, v2_f32 b) NO_EXCEPT
{
    return {a.x - b.x, a.y - b.y};
}

template<typename T>
FORCE_INLINE
void vec2_sub(T* const __restrict vec, const T* const __restrict b) NO_EXCEPT
{
    vec->x -= b->x;
    vec->y -= b->y;
}

template<typename T>
FORCE_INLINE
void vec2_mul(T* const __restrict vec, const T* const __restrict a, f32 s) NO_EXCEPT
{
    vec->x = a->x * s;
    vec->y = a->y * s;
}

template<typename T>
CONSTEXPR FORCE_INLINE
T vec2_mul(T a, f32 s) NO_EXCEPT
{
    return {a.x * s, a.y * s};
}

FORCE_INLINE
v2_f32 operator*(v2_f32 a, f32 s) NO_EXCEPT
{
    return {a.x * s, a.y * s};
}

template<typename T>
FORCE_INLINE
void vec2_mul(T* const vec, f32 s) NO_EXCEPT
{
    vec->x *= s;
    vec->y *= s;
}

template<typename T>
FORCE_INLINE
auto vec2_mul(const T* const a, const T* const b) NO_EXCEPT -> decltype(a->x)
{
    return a->x * b->x + a->y * b->y;
}

template<typename T>
FORCE_INLINE
void vec2_mul(T* const __restrict vec, const T* const __restrict a, const T* const __restrict b) NO_EXCEPT
{
    vec->x = a->x * b->x;
    vec->y = a->y * b->y;
}

template<typename T>
CONSTEXPR FORCE_INLINE
T vec2_mul(T a, T b) NO_EXCEPT
{
    return {a.x * b.x, a.y * b.y};
}

template<typename T>
FORCE_INLINE
void vec2_mul(T* const __restrict vec, const T* const __restrict b) NO_EXCEPT
{
    vec->x *= b->x;
    vec->y *= b->y;
}

template<typename T>
FORCE_INLINE
void vec2_fma(T* const __restrict vec, const T* const __restrict a, const T* const __restrict b, f32 scalar) NO_EXCEPT
{
    vec->x = a->x + b->x * scalar;
    vec->y = a->y + b->y * scalar;
}

template<typename T>
CONSTEXPR FORCE_INLINE
T vec2_fma(T a, T b, f32 scalar) NO_EXCEPT
{
    return {a.x + b.x * scalar, a.y + b.y * scalar};
}

template<typename T>
FORCE_INLINE
auto vec2_cross(const T* const a, const T* const b) NO_EXCEPT -> decltype(a->x)
{
    return a->x * b->y - a->y * b->x;
}

template<typename T>
FORCE_INLINE
auto vec2_cross(const T* const a, const T* const b, const T* const c) NO_EXCEPT -> decltype(a->x)
{
    return (b->x - a->x) * (c->y - a->y) - (b->y - a->y) * (c->x - a->x);
}

template<typename T>
FORCE_INLINE
auto vec2_cross(T a, T b) NO_EXCEPT -> decltype(a.x)
{
    return a.x * b.y - a.y * b.x;
}

template<typename T>
FORCE_INLINE
auto vec2_cross(T a, T b, T c) NO_EXCEPT -> decltype(a.x)
{
    return (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
}

template<typename T>
FORCE_INLINE
auto vec2_dot(const T* const a, const T* const b) NO_EXCEPT -> decltype(a->x)
{
    return a->x * b->x + a->y * b->y;
}

template<typename T>
FORCE_INLINE
auto vec2_dot(T a, T b) NO_EXCEPT -> decltype(a.x)
{
    return a.x * b.x + a.y * b.y;
}

template<typename T>
FORCE_INLINE
T vec3_length(T x, T y, T z) NO_EXCEPT
{
    return intrin_sqrt_f32(x * x + y * y + z * z);
}

template<typename T>
FORCE_INLINE
f32 vec3_length(const T* const vec) NO_EXCEPT
{
    return intrin_sqrt_f32(vec->x * vec->x + vec->y * vec->y + vec->z * vec->z);
}

template<typename T>
FORCE_INLINE
f32 vec3_length(T vec) NO_EXCEPT
{
    return intrin_sqrt_f32(vec.x * vec.x + vec.y * vec.y + vec.z * vec.z);
}

// f32: fast reciprocal square root (approximation)
// f64: exact (sqrt + division), e.g. for simulations that need the full precision
template<typename T>
FORCE_INLINE
void vec3_normalize(T* const vec) NO_EXCEPT
{
    IF_CONSTEXPR (sizeof(vec->x) == sizeof(f64)) {
        const f64 l = intrin_sqrt_f64(vec->x * vec->x + vec->y * vec->y + vec->z * vec->z);

        vec->x /= l;
        vec->y /= l;
        vec->z /= l;
    } else {
        const f32 d = intrin_rsqrt_f32(vec->x * vec->x + vec->y * vec->y + vec->z * vec->z);

        vec->x *= d;
        vec->y *= d;
        vec->z *= d;
    }
}

// Returns the normalized vector (f32 = fast approximation, f64 = exact, like vec3_normalize(T*))
template<typename T>
CONSTEXPR FORCE_INLINE
T vec3_normalize(T vec) NO_EXCEPT
{
    vec3_normalize(&vec);

    return vec;
}

// Angle of the vector in the x/y plane [rad] = atan2(y, x), range [-pi, pi]
template<typename T>
FORCE_INLINE
auto vec2_atan2(T vec) NO_EXCEPT -> decltype(vec.x)
{
    IF_CONSTEXPR (sizeof(vec.x) == sizeof(f64)) {
        return atan2(vec.y, vec.x);
    } else {
        return atan2f(vec.y, vec.x);
    }
}

// Angle of the vector in the x/y plane [rad] = atan2(y, x), range [-pi, pi] (z is ignored)
template<typename T>
FORCE_INLINE
auto vec3_atan2(T vec) NO_EXCEPT -> decltype(vec.x)
{
    return vec2_atan2(vec);
}

// Rotations around the axes (right handed, counter clockwise for a positive angle when looking against the axis)
// The angle has the component type of the vector (f32 or f64 math)
template<typename T>
FORCE_INLINE
T vec3_rot_x(T vec, decltype(T::x) angle) NO_EXCEPT
{
    decltype(T::x) c;
    decltype(T::x) s;
    IF_CONSTEXPR (sizeof(vec.x) == sizeof(f64)) {
        SINCOS(angle, s, c);
    } else {
        SINCOSF(angle, s, c);
    }

    return {vec.x, c * vec.y - s * vec.z, s * vec.y + c * vec.z};
}

template<typename T>
FORCE_INLINE
T vec3_rot_y(T vec, decltype(T::x) angle) NO_EXCEPT
{
    decltype(T::x) c;
    decltype(T::x) s;
    IF_CONSTEXPR (sizeof(vec.x) == sizeof(f64)) {
        SINCOS(angle, s, c);
    } else {
        SINCOSF(angle, s, c);
    }

    return {c * vec.x + s * vec.z, vec.y, c * vec.z - s * vec.x};
}

template<typename T>
FORCE_INLINE
T vec3_rot_z(T vec, decltype(T::x) angle) NO_EXCEPT
{
    decltype(T::x) c;
    decltype(T::x) s;
    IF_CONSTEXPR (sizeof(vec.x) == sizeof(f64)) {
        SINCOS(angle, s, c);
    } else {
        SINCOSF(angle, s, c);
    }

    return {c * vec.x - s * vec.y, s * vec.x + c * vec.y, vec.z};
}

template<typename T>
FORCE_INLINE
auto vec3_sum(const T* const vec) NO_EXCEPT -> decltype(vec->x)
{
    return vec->x + vec->y + vec->z;
}

template<typename T>
FORCE_INLINE
auto vec3_sum(T vec) NO_EXCEPT -> decltype(vec.x)
{
    return vec.x + vec.y + vec.z;
}

template<typename T>
FORCE_INLINE
void vec3_add(T* const __restrict vec, const T* const __restrict a, const T* const __restrict b) NO_EXCEPT
{
    vec->x = a->x + b->x;
    vec->y = a->y + b->y;
    vec->z = a->z + b->z;
}

template<typename T>
CONSTEXPR FORCE_INLINE
T vec3_add(T a, T b) NO_EXCEPT
{
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

FORCE_INLINE
v3_f32 operator+(const v3_f32& a, const v3_f32& b) NO_EXCEPT
{
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}

template<typename T>
FORCE_INLINE
void vec3_add(T* const __restrict vec, const T* const __restrict b) NO_EXCEPT
{
    vec->x += b->x;
    vec->y += b->y;
    vec->z += b->z;
}

template<typename T>
FORCE_INLINE
void vec3_sub(T* const __restrict vec, const T* const __restrict a, const T* const __restrict b) NO_EXCEPT
{
    vec->x = a->x - b->x;
    vec->y = a->y - b->y;
    vec->z = a->z - b->z;
}

template<typename T>
CONSTEXPR FORCE_INLINE
T vec3_sub(T a, T b) NO_EXCEPT
{
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

FORCE_INLINE
v3_f32 operator-(const v3_f32& a, const v3_f32& b) NO_EXCEPT
{
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}

template<typename T>
FORCE_INLINE
void vec3_sub(T* const __restrict vec, const T* const __restrict b) NO_EXCEPT
{
    vec->x -= b->x;
    vec->y -= b->y;
    vec->z -= b->z;
}

// The scalar has the component type of the vector (f32 for v3_f32, f64 for v3_f64 -> no precision loss)
template<typename T>
FORCE_INLINE
void vec3_mul(T* const __restrict vec, const T* const __restrict a, decltype(T::x) s) NO_EXCEPT
{
    vec->x = a->x * s;
    vec->y = a->y * s;
    vec->z = a->z * s;
}

template<typename T>
CONSTEXPR FORCE_INLINE
T vec3_mul(T a, T b) NO_EXCEPT
{
    return {a.x * b.x, a.y * b.y, a.z * b.z};
}

template<typename T>
FORCE_INLINE
void vec3_mul(T* const vec, decltype(T::x) s) NO_EXCEPT
{
    vec->x *= s;
    vec->y *= s;
    vec->z *= s;
}

template<typename T>
CONSTEXPR FORCE_INLINE
T vec3_mul(const T& vec, decltype(T::x) s) NO_EXCEPT
{
    return {vec.x * s, vec.y * s, vec.z * s};
}

FORCE_INLINE
v3_f32 operator*(const v3_f32& vec, f32 s) NO_EXCEPT
{
    return {vec.x * s, vec.y * s, vec.z * s};
}

template<typename T>
FORCE_INLINE
auto vec3_mul(const T* const a, const T* const b) NO_EXCEPT -> decltype(a->x)
{
    return a->x * b->x + a->y * b->y + a->z * b->z;
}

template<typename T>
FORCE_INLINE
void vec3_mul(T* const __restrict vec, const T* const __restrict a, const T* const __restrict b) NO_EXCEPT
{
    vec->x = a->x * b->x;
    vec->y = a->y * b->y;
    vec->z = a->z * b->z;
}

template<typename T>
FORCE_INLINE
void vec3_mul(T* const __restrict vec, const T* const __restrict b) NO_EXCEPT
{
    vec->x *= b->x;
    vec->y *= b->y;
    vec->z *= b->z;
}

template<typename T>
FORCE_INLINE
void vec3_fma(T* const __restrict vec, const T* const __restrict a, const T* const __restrict b, decltype(T::x) scalar) NO_EXCEPT
{
    vec->x = a->x + b->x * scalar;
    vec->y = a->y + b->y * scalar;
    vec->z = a->z + b->z * scalar;
}

template<typename T>
CONSTEXPR FORCE_INLINE
T vec3_fma(T a, T b, decltype(T::x) scalar) NO_EXCEPT
{
    return {a.x + b.x * scalar, a.y + b.y * scalar, a.z + b.z * scalar};
}

// t = 0 -> a, t = 1 -> b
template<typename T>
CONSTEXPR FORCE_INLINE
T vec3_lerp(T a, T b, decltype(T::x) t) NO_EXCEPT
{
    return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t};
}

// Squared distance between two points, cheaper than the distance if it's only compared
template<typename T>
CONSTEXPR FORCE_INLINE
auto vec3_distance2(T a, T b) NO_EXCEPT -> decltype(a.x)
{
    return (a.x - b.x) * (a.x - b.x) + (a.y - b.y) * (a.y - b.y) + (a.z - b.z) * (a.z - b.z);
}

CONSTEXPR FORCE_INLINE
f32 vec3_distance2(const f32 a[3], const f32 b[3]) NO_EXCEPT
{
    return (a[0] - b[0]) * (a[0] - b[0]) + (a[1] - b[1]) * (a[1] - b[1]) + (a[2] - b[2]) * (a[2] - b[2]);
}

FORCE_INLINE
f32 vec3_distance(v3_f32 a, v3_f32 b) NO_EXCEPT
{
    return intrin_sqrt_f32(vec3_distance2(a, b));
}

// Normalized direction from a to b (exact, vec3_normalize is an approximation), +z if both points are the same
FORCE_INLINE
v3_f32 vec3_direction(v3_f32 a, v3_f32 b) NO_EXCEPT
{
    const f32 length = vec3_distance(a, b);
    if (length < 0.0001f) {
        return {0.0f, 0.0f, 1.0f};
    }

    return {(b.x - a.x) / length, (b.y - a.y) / length, (b.z - a.z) / length};
}

// Point on a circle around the y axis, the angle [rad] starts at +z and turns to +x
FORCE_INLINE
v3_f32 vec3_cylindrical(f32 angle, f32 radius, f32 height) NO_EXCEPT
{
    f32 s;
    f32 c;
    SINCOSF(angle, s, c);

    return {s * radius, height, c * radius};
}

template<typename T>
FORCE_INLINE
void vec3_cross(T* const __restrict vec, const T* const __restrict a, const T* const __restrict b) NO_EXCEPT
{
    vec->x = a->y * b->z - a->z * b->y;
    vec->y = a->z * b->x - a->x * b->z;
    vec->z = a->x * b->y - a->y * b->x;
}

template<typename T>
CONSTEXPR FORCE_INLINE
T vec3_cross(T a, T b) NO_EXCEPT
{
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}

// Very often we need to create the cross and then normalize it
// This function does both
template<typename T>
FORCE_INLINE
T vec3_cross_normalized(T a, T b) NO_EXCEPT
{
    T cross = {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};

    const f32 d = intrin_rsqrt_f32(cross.x * cross.x + cross.y * cross.y + cross.z * cross.z);
    cross.x *= d;
    cross.y *= d;
    cross.z *= d;

    return cross;
}

template<typename T>
FORCE_INLINE
auto vec3_dot(const T* const a, const T* const b) NO_EXCEPT -> decltype(a->x)
{
    return a->x * b->x + a->y * b->y + a->z * b->z;
}

template<typename T>
FORCE_INLINE
auto vec3_dot(T a, T b) NO_EXCEPT -> decltype(a.x)
{
    return a.x * b.x + a.y * b.y + a.z * b.z;
}

template<typename T>
FORCE_INLINE
T vec4_length(T x, T y, T z, T w) NO_EXCEPT
{
    return intrin_sqrt_f32(x * x + y * y + z * z + w * w);
}

template<typename T>
FORCE_INLINE
f32 vec4_length(const T* const vec) NO_EXCEPT
{
    return intrin_sqrt_f32(vec->x * vec->x + vec->y * vec->y + vec->z * vec->z + vec->w * vec->w);
}

template<typename T>
FORCE_INLINE
f32 vec4_length(const T& vec) NO_EXCEPT
{
    return intrin_sqrt_f32(vec.x * vec.x + vec.y * vec.y + vec.z * vec.z + vec.w * vec.w);
}

template<typename T>
FORCE_INLINE
void vec4_normalize(T* const vec) NO_EXCEPT
{
    const f32 d = intrin_rsqrt_f32(vec->x * vec->x + vec->y * vec->y + vec->z * vec->z + vec->w * vec->w);

    vec->x *= d;
    vec->y *= d;
    vec->z *= d;
    vec->w *= d;
}

template<typename T>
FORCE_INLINE
auto vec4_sum(const T* const vec) NO_EXCEPT -> decltype(vec->x)
{
    return vec->x + vec->y + vec->z + vec->w;
}

template<typename T>
FORCE_INLINE
auto vec4_sum(const T& vec) NO_EXCEPT -> decltype(vec.x)
{
    return vec.x + vec.y + vec.z + vec.w;
}

// @todo Implement simd versions
template<typename T>
FORCE_INLINE
void vec4_add(T* const __restrict vec, const T* const __restrict a, const T* const __restrict b) NO_EXCEPT
{
    vec->x = a->x + b->x;
    vec->y = a->y + b->y;
    vec->z = a->z + b->z;
    vec->w = a->w + b->w;
}

template<typename T>
CONSTEXPR FORCE_INLINE
T vec4_add(const T& a, const T& b) NO_EXCEPT
{
    return {a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w};
}

FORCE_INLINE
v4_f32 operator+(const v4_f32& a, const v4_f32& b) NO_EXCEPT
{
    return {a.x + b.x, a.y + b.y, a.z + b.z, a.w + b.w};
}

template<typename T>
FORCE_INLINE
void vec4_add(T* const __restrict vec, const T* const __restrict b) NO_EXCEPT
{
    vec->x += b->x;
    vec->y += b->y;
    vec->z += b->z;
    vec->w += b->w;
}

template<typename T>
FORCE_INLINE
void vec4_sub(T* const __restrict vec, const T* const __restrict a, const T* const __restrict b) NO_EXCEPT
{
    vec->x = a->x - b->x;
    vec->y = a->y - b->y;
    vec->z = a->z - b->z;
    vec->w = a->w - b->w;
}

template<typename T>
CONSTEXPR FORCE_INLINE
T vec4_sub(const T& a, const T& b) NO_EXCEPT
{
    return {a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w};
}

FORCE_INLINE
v4_f32 operator-(const v4_f32& a, const v4_f32& b) NO_EXCEPT
{
    return {a.x - b.x, a.y - b.y, a.z - b.z, a.w - b.w};
}

template<typename T>
FORCE_INLINE
void vec4_sub(T* const __restrict vec, const T* const __restrict b) NO_EXCEPT
{
    vec->x -= b->x;
    vec->y -= b->y;
    vec->z -= b->z;
    vec->w -= b->w;
}

template<typename T>
FORCE_INLINE
void vec4_mul(T* const __restrict vec, const T* const __restrict a, f32 s) NO_EXCEPT
{
    vec->x = a->x * s;
    vec->y = a->y * s;
    vec->z = a->z * s;
    vec->w = a->w * s;
}

template<typename T>
FORCE_INLINE
void vec4_mul(T* const vec, f32 s) NO_EXCEPT
{
    vec->x *= s;
    vec->y *= s;
    vec->z *= s;
    vec->w *= s;
}

template<typename T>
CONSTEXPR FORCE_INLINE
T vec4_mul(const T& vec, f32 s) NO_EXCEPT
{
    return {vec.x * s, vec.y * s, vec.z * s, vec.w * s};
}

FORCE_INLINE
v4_f32 operator*(const v4_f32& vec, f32 s) NO_EXCEPT
{
    return {vec.x * s, vec.y * s, vec.z * s, vec.w * s};
}

template<typename T>
FORCE_INLINE
auto vec4_mul(const T* const a, const T* const b) NO_EXCEPT -> decltype(a->x)
{
    return a->x * b->x + a->y * b->y + a->z * b->z + a->w * b->w;
}

template<typename T>
FORCE_INLINE
void vec4_mul(T* const __restrict vec, const T* const __restrict a, const T* const __restrict b) NO_EXCEPT
{
    vec->x = a->x * b->x;
    vec->y = a->y * b->y;
    vec->z = a->z * b->z;
    vec->w = a->w * b->w;
}

// @bug shouldn't this return a f32?
template<typename T>
CONSTEXPR FORCE_INLINE
T vec4_mul(T a, T b) NO_EXCEPT
{
    return {a.x * b.x, a.y * b.y, a.z * b.z, a.w * b.w};
}

template<typename T>
FORCE_INLINE
void vec4_mul(T* const __restrict vec, const T* const __restrict b) NO_EXCEPT
{
    vec->x *= b->x;
    vec->y *= b->y;
    vec->z *= b->z;
    vec->w *= b->w;
}

template<typename T>
FORCE_INLINE
auto vec4_dot(const T* const a, const T* const b) NO_EXCEPT -> decltype(a->x)
{
    return a->x * b->x + a->y * b->y + a->z * b->z + a->w * b->w;
}

template<typename T>
FORCE_INLINE
auto vec4_dot(T a, T b) NO_EXCEPT -> decltype(a.x)
{
    return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w;
}

template<typename T>
FORCE_INLINE
void vec4_cross(T* const __restrict vec, const T* const __restrict a, const T* const __restrict b, const T* const __restrict c) NO_EXCEPT
{
    const auto d1 = b->z * c->w - b->w * c->z;
    const auto d2 = b->y * c->w - b->w * c->y;
    const auto d3 = b->y * c->z - b->z * c->y;
    const auto d4 = b->x * c->w - b->w * c->x;
    const auto d5 = b->x * c->z - b->z * c->x;
    const auto d6 = b->x * c->y - b->y * c->x;

    vec->x = a->y * d1 - a->z * d2 + a->w * d3;
    vec->y = -(a->x * d1 - a->z * d4 + a->w * d5);
    vec->z = a->x * d2 - a->y * d4 + a->w * d6;
    vec->w = -(a->x * d3 - a->y * d5 + a->z * d6);
}

template<typename T>
CONSTEXPR FORCE_INLINE
T vec4_cross(T a, T b, T c) NO_EXCEPT
{
    const auto d1 = b.z * c.w - b.w * c.z;
    const auto d2 = b.y * c.w - b.w * c.y;
    const auto d3 = b.y * c.z - b.z * c.y;
    const auto d4 = b.x * c.w - b.w * c.x;
    const auto d5 = b.x * c.z - b.z * c.x;
    const auto d6 = b.x * c.y - b.y * c.x;

    return {
        a.y * d1 - a.z * d2 + a.w * d3,
        -(a.x * d1 - a.z * d4 + a.w * d5),
        a.x * d2 - a.y * d4 + a.w * d6,
        -(a.x * d3 - a.y * d5 + a.z * d6)
    };
}

CONSTEXPR FORCE_INLINE
void mat3_identity(f32 matrix[9]) NO_EXCEPT
{
    matrix[0] = 1.0f; matrix[1] = 0.0f; matrix[2] = 0.0f;
    matrix[3] = 0.0f; matrix[4] = 1.0f; matrix[5] = 0.0f;
    matrix[6] = 0.0f; matrix[7] = 0.0f; matrix[8] = 1.0f;
}

CONSTEXPR FORCE_INLINE
void mat3_identity_sparse(f32 matrix[9]) NO_EXCEPT
{
    matrix[0] = 1.0f; matrix[4] = 1.0f; matrix[8] = 1.0f;
}

CONSTEXPR FORCE_INLINE
void mat4_identity(f32 matrix[16]) NO_EXCEPT
{
    matrix[0] = 1.0f;  matrix[1] = 0.0f;  matrix[2] = 0.0f;  matrix[3] = 0.0f;
    matrix[4] = 0.0f;  matrix[5] = 1.0f;  matrix[6] = 0.0f;  matrix[7] = 0.0f;
    matrix[8] = 0.0f;  matrix[9] = 0.0f;  matrix[10] = 1.0f; matrix[11] = 0.0f;
    matrix[12] = 0.0f; matrix[13] = 0.0f; matrix[14] = 0.0f; matrix[15] = 1.0f;
}

FORCE_INLINE CONSTEXPR
void mat4_identity_sparse(f32 matrix[16]) NO_EXCEPT
{
    matrix[0] = 1.0f; matrix[5] = 1.0f; matrix[10] = 1.0f; matrix[15] = 1.0f;
}

#if defined(__SSE4_2__)
    FORCE_INLINE
    void mat4_identity(__m128 matrix[4]) NO_EXCEPT
    {
        matrix[0] = _mm_set_ps(1.0f, 0.0f, 0.0f, 0.0f);
        matrix[1] = _mm_set_ps(0.0f, 1.0f, 0.0f, 0.0f);
        matrix[2] = _mm_set_ps(0.0f, 0.0f, 1.0f, 0.0f);
        matrix[3] = _mm_set_ps(0.0f, 0.0f, 0.0f, 1.0f);
    }
#endif

// x, y, z need to be normalized
// https://en.wikipedia.org/wiki/Rodrigues%27_rotation_formula
inline
void mat4_rotation_row_major(f32 matrix[16], f32 x, f32 y, f32 z, f32 angle) NO_EXCEPT
{
    ASSERT_TRUE(fabsf(x * x + y * y + z * z - 1.0f) < 0.0001f);

    f32 s;
    f32 c;
    SINCOSF(angle, s, c);

    const f32 m = 1 - c;

    const f32 mx = m * x;
    const f32 my = m * y;
    const f32 mz = m * z;

    const f32 xs = x * s;
    const f32 ys = y * s;
    const f32 zs = z * s;

    const f32 mxy = mx * y;
    const f32 mzx = mz * x;
    const f32 myz = my * z;

    matrix[0] = mx * x + c;
    matrix[1] = mxy - zs;
    matrix[2] = mzx + ys;
    matrix[3] = 0.0f;

    matrix[4] = mxy + zs;
    matrix[5] = my * y + c;
    matrix[6] = myz - xs;
    matrix[7] = 0.0f;

    matrix[8] = mzx - ys;
    matrix[9] = myz + xs;
    matrix[10] = mz * z + c;
    matrix[11] = 0.0f;

    matrix[12] = 0.0f;
    matrix[13] = 0.0f;
    matrix[14] = 0.0f;
    matrix[15] = 1.0f;
}

inline
void mat4_rotation_row_major(f32 matrix[16], f32 pitch, f32 yaw, f32 roll) NO_EXCEPT
{
    f32 cos_pitch;
    f32 sin_pitch;
    SINCOSF(pitch, sin_pitch, cos_pitch);

    f32 cos_yaw;
    f32 sin_yaw;
    SINCOSF(yaw, sin_yaw, cos_yaw);

    f32 cos_roll;
    f32 sin_roll;
    SINCOSF(roll, sin_roll, cos_roll);

    matrix[0] = cos_yaw * cos_roll;
    matrix[1] = cos_yaw * sin_roll;
    matrix[2] = -sin_yaw;
    matrix[3] = 0.0f;

    const f32 sin_pitch_sin_yaw = sin_pitch * sin_yaw;
    matrix[4] = sin_pitch_sin_yaw * cos_roll - cos_pitch * sin_roll;
    matrix[5] = sin_pitch_sin_yaw * sin_roll + cos_pitch * cos_roll;
    matrix[6] = sin_pitch * cos_yaw;
    matrix[7] = 0.0f;

    const f32 cos_pitch_sin_yaw = cos_pitch * sin_yaw;
    matrix[8] = cos_pitch_sin_yaw * cos_roll + sin_pitch * sin_roll;
    matrix[9] = cos_pitch_sin_yaw * sin_roll - sin_pitch * cos_roll;
    matrix[10] = cos_pitch * cos_yaw;
    matrix[11] = 0.0f;

    matrix[12] = 0.0f;
    matrix[13] = 0.0f;
    matrix[14] = 0.0f;
    matrix[15] = 1.0f;
}

CONSTEXPR FORCE_INLINE
void mat3vec3_mult_row_major(const f32* __restrict matrix, const f32* __restrict vector, f32* __restrict result) NO_EXCEPT
{
    result[0] = matrix[0] * vector[0] + matrix[1] * vector[1] + matrix[2] * vector[2];
    result[1] = matrix[3] * vector[0] + matrix[4] * vector[1] + matrix[5] * vector[2];
    result[2] = matrix[6] * vector[0] + matrix[7] * vector[1] + matrix[8] * vector[2];
}

FORCE_INLINE
void mat4vec4_mult_row_major(
    const f32* __restrict matrix,
    const f32* __restrict vector,
    f32* __restrict result,
    MAYBE_UNUSED int32 steps = 4
) NO_EXCEPT
{
    #if defined(__SSE4_2__)
        if (steps >= 4) {
            // @todo implement SVE solution for arm
            __m128 vec = _mm_load_ps(vector);

            // Load each row of the 4x4 matrix
            __m128 row0 = _mm_load_ps(&matrix[0]);
            __m128 row1 = _mm_load_ps(&matrix[4]);
            __m128 row2 = _mm_load_ps(&matrix[8]);
            __m128 row3 = _mm_load_ps(&matrix[12]);

            // Multiply and horizontal add (dot product)
            __m128 res = _mm_set_ps(
                _mm_cvtss_f32(_mm_dp_ps(row3, vec, 0xF1)), // row3 · vec
                _mm_cvtss_f32(_mm_dp_ps(row2, vec, 0xF1)), // row2 · vec
                _mm_cvtss_f32(_mm_dp_ps(row1, vec, 0xF1)), // row1 · vec
                _mm_cvtss_f32(_mm_dp_ps(row0, vec, 0xF1))  // row0 · vec
            );

            _mm_store_ps(result, res);
        } else {
    #endif

    result[0] = matrix[0] * vector[0] + matrix[1] * vector[1] + matrix[2] * vector[2] + matrix[3] * vector[3];
    result[1] = matrix[4] * vector[0] + matrix[5] * vector[1] + matrix[6] * vector[2] + matrix[7] * vector[3];
    result[2] = matrix[8] * vector[0] + matrix[9] * vector[1] + matrix[10] * vector[2] + matrix[11] * vector[3];
    result[3] = matrix[12] * vector[0] + matrix[13] * vector[1] + matrix[14] * vector[2] + matrix[15] * vector[3];

    PSEUDO_USE(steps);

    #if defined(__SSE4_2__)
        }
    #endif
}

FORCE_INLINE
void mat4vec4_mult_row_major(
    const v16_f32* __restrict matrix,
    const f32* __restrict vector,
    f32* __restrict result,
    MAYBE_UNUSED int32 steps = 4
) NO_EXCEPT
{
    #if defined(__SSE4_2__)
        if (steps >= 4) {
            __m128 vec = _mm_load_ps(vector);

            // Multiply and horizontal add (dot product)
            __m128 res = _mm_set_ps(
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[3], vec, 0xF1)), // row3 · vec
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[2], vec, 0xF1)), // row2 · vec
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[1], vec, 0xF1)), // row1 · vec
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[0], vec, 0xF1))  // row0 · vec
            );

            _mm_store_ps(result, res);
        } else {
    #endif

    result[0] = matrix->vec[0] * vector[0] + matrix->vec[1] * vector[1] + matrix->vec[2] * vector[2] + matrix->vec[3] * vector[3];
    result[1] = matrix->vec[4] * vector[0] + matrix->vec[5] * vector[1] + matrix->vec[6] * vector[2] + matrix->vec[7] * vector[3];
    result[2] = matrix->vec[8] * vector[0] + matrix->vec[9] * vector[1] + matrix->vec[10] * vector[2] + matrix->vec[11] * vector[3];
    result[3] = matrix->vec[12] * vector[0] + matrix->vec[13] * vector[1] + matrix->vec[14] * vector[2] + matrix->vec[15] * vector[3];

    PSEUDO_USE(steps);

    #if defined(__SSE4_2__)
        }
    #endif
}

FORCE_INLINE
v4_f32 mat4vec4_mult_row_major(const f32* __restrict matrix, const f32* __restrict vector, MAYBE_UNUSED int32 steps = 4) NO_EXCEPT
{
    alignas(16) v4_f32 result;

    #if defined(__SSE4_2__)
        if (steps >= 4) {
            // @todo implement SVE solution for arm
            __m128 vec = _mm_load_ps(vector);

            // Load each row of the 4x4 matrix
            __m128 row0 = _mm_load_ps(&matrix[0]);
            __m128 row1 = _mm_load_ps(&matrix[4]);
            __m128 row2 = _mm_load_ps(&matrix[8]);
            __m128 row3 = _mm_load_ps(&matrix[12]);

            // Multiply and horizontal add (dot product)
            __m128 res = _mm_set_ps(
                _mm_cvtss_f32(_mm_dp_ps(row3, vec, 0xF1)), // row3 · vec
                _mm_cvtss_f32(_mm_dp_ps(row2, vec, 0xF1)), // row2 · vec
                _mm_cvtss_f32(_mm_dp_ps(row1, vec, 0xF1)), // row1 · vec
                _mm_cvtss_f32(_mm_dp_ps(row0, vec, 0xF1))  // row0 · vec
            );

            _mm_store_ps(result.vec, res);
        } else {
    #endif

    result.x = matrix[0] * vector[0] + matrix[1] * vector[1] + matrix[2] * vector[2] + matrix[3] * vector[3];
    result.y = matrix[4] * vector[0] + matrix[5] * vector[1] + matrix[6] * vector[2] + matrix[7] * vector[3];
    result.z = matrix[8] * vector[0] + matrix[9] * vector[1] + matrix[10] * vector[2] + matrix[11] * vector[3];
    result.w = matrix[12] * vector[0] + matrix[13] * vector[1] + matrix[14] * vector[2] + matrix[15] * vector[3];

    PSEUDO_USE(steps);

    #if defined(__SSE4_2__)
        }
    #endif

    return result;
}

FORCE_INLINE
v4_f32 mat4vec4_mult_row_major(const v16_f32* __restrict matrix, const v4_f32* __restrict vector, MAYBE_UNUSED int32 steps = 4) NO_EXCEPT
{
    alignas(16) v4_f32 result;

    #if defined(__SSE4_2__)
        if (steps >= 4) {
            // Multiply and horizontal add (dot product)
            result.s_16 = _mm_set_ps(
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[3], vector->s_16, 0xF1)), // row3 · vec
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[2], vector->s_16, 0xF1)), // row2 · vec
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[1], vector->s_16, 0xF1)), // row1 · vec
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[0], vector->s_16, 0xF1))  // row0 · vec
            );
        } else {
    #endif

    result.x = matrix->vec[0] * vector->vec[0] + matrix->vec[1] * vector->vec[1] + matrix->vec[2] * vector->vec[2] + matrix->vec[3] * vector->vec[3];
    result.y = matrix->vec[4] * vector->vec[0] + matrix->vec[5] * vector->vec[1] + matrix->vec[6] * vector->vec[2] + matrix->vec[7] * vector->vec[3];
    result.z = matrix->vec[8] * vector->vec[0] + matrix->vec[9] * vector->vec[1] + matrix->vec[10] * vector->vec[2] + matrix->vec[11] * vector->vec[3];
    result.w = matrix->vec[12] * vector->vec[0] + matrix->vec[13] * vector->vec[1] + matrix->vec[14] * vector->vec[2] + matrix->vec[15] * vector->vec[3];

    PSEUDO_USE(steps);

    #if defined(__SSE4_2__)
        }
    #endif

    return result;
}

FORCE_INLINE
void mat4vec4_mult_row_major(const v16_f32* __restrict matrix, const v4_f32* __restrict vector, v4_f32* __restrict result, MAYBE_UNUSED int32 steps = 4) NO_EXCEPT
{
    #if defined(__SSE4_2__)
        if (steps >= 4) {
            // Multiply and horizontal add (dot product)
            __m128 res = _mm_set_ps(
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[3], vector->s_16, 0xF1)), // row3 · vec
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[2], vector->s_16, 0xF1)), // row2 · vec
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[1], vector->s_16, 0xF1)), // row1 · vec
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[0], vector->s_16, 0xF1))  // row0 · vec
            );

            _mm_store_ps(result->vec, res);
        } else {
    #endif

    result->x = matrix->vec[0] * vector->vec[0] + matrix->vec[1] * vector->vec[1] + matrix->vec[2] * vector->vec[2] + matrix->vec[3] * vector->vec[3];
    result->y = matrix->vec[4] * vector->vec[0] + matrix->vec[5] * vector->vec[1] + matrix->vec[6] * vector->vec[2] + matrix->vec[7] * vector->vec[3];
    result->z = matrix->vec[8] * vector->vec[0] + matrix->vec[9] * vector->vec[1] + matrix->vec[10] * vector->vec[2] + matrix->vec[11] * vector->vec[3];
    result->w = matrix->vec[12] * vector->vec[0] + matrix->vec[13] * vector->vec[1] + matrix->vec[14] * vector->vec[2] + matrix->vec[15] * vector->vec[3];

    PSEUDO_USE(steps);

    #if defined(__SSE4_2__)
        }
    #endif
}

FORCE_INLINE
void mat4vec4_mult_row_major(const v16_f32* __restrict matrix, const v4_f32* __restrict vector, f32* __restrict result, MAYBE_UNUSED int32 steps = 4) NO_EXCEPT
{
    #if defined(__SSE4_2__)
        if (steps >= 4) {
            // Multiply and horizontal add (dot product)
            __m128 res = _mm_set_ps(
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[3], vector->s_16, 0xF1)), // row3 · vec
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[2], vector->s_16, 0xF1)), // row2 · vec
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[1], vector->s_16, 0xF1)), // row1 · vec
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[0], vector->s_16, 0xF1))  // row0 · vec
            );

            _mm_store_ps(result, res);
        } else {
    #endif

    result[0] = matrix->vec[0] * vector->vec[0] + matrix->vec[1] * vector->vec[1] + matrix->vec[2] * vector->vec[2] + matrix->vec[3] * vector->vec[3];
    result[1] = matrix->vec[4] * vector->vec[0] + matrix->vec[5] * vector->vec[1] + matrix->vec[6] * vector->vec[2] + matrix->vec[7] * vector->vec[3];
    result[2] = matrix->vec[8] * vector->vec[0] + matrix->vec[9] * vector->vec[1] + matrix->vec[10] * vector->vec[2] + matrix->vec[11] * vector->vec[3];
    result[3] = matrix->vec[12] * vector->vec[0] + matrix->vec[13] * vector->vec[1] + matrix->vec[14] * vector->vec[2] + matrix->vec[15] * vector->vec[3];

    PSEUDO_USE(steps);

    #if defined(__SSE4_2__)
        }
    #endif
}

FORCE_INLINE
void mat4vec4_mult_scalar_row_major(const v16_f32* __restrict matrix, const v4_f32* __restrict vector, v4_f32* __restrict result) NO_EXCEPT
{
    result->x = matrix->vec[0] * vector->vec[0] + matrix->vec[1] * vector->vec[1] + matrix->vec[2] * vector->vec[2] + matrix->vec[3] * vector->vec[3];
    result->y = matrix->vec[4] * vector->vec[0] + matrix->vec[5] * vector->vec[1] + matrix->vec[6] * vector->vec[2] + matrix->vec[7] * vector->vec[3];
    result->z = matrix->vec[8] * vector->vec[0] + matrix->vec[9] * vector->vec[1] + matrix->vec[10] * vector->vec[2] + matrix->vec[11] * vector->vec[3];
    result->w = matrix->vec[12] * vector->vec[0] + matrix->vec[13] * vector->vec[1] + matrix->vec[14] * vector->vec[2] + matrix->vec[15] * vector->vec[3];
}

FORCE_INLINE
v4_f32 mat4vec4_mult_sse_row_major(const v16_f32* __restrict matrix, const v4_f32* __restrict vector, MAYBE_UNUSED int32 steps = 4) NO_EXCEPT
{
    alignas(16) v4_f32 result;

    #if defined(__SSE4_2__)
        if (steps >= 4) {
            // Multiply and horizontal add (dot product)
            result.s_16 = _mm_set_ps(
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[3], vector->s_16, 0xF1)), // row3 · vec
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[2], vector->s_16, 0xF1)), // row2 · vec
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[1], vector->s_16, 0xF1)), // row1 · vec
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[0], vector->s_16, 0xF1))  // row0 · vec
            );
        } else {
    #endif

    result.x = matrix->vec[0] * vector->vec[0] + matrix->vec[1] * vector->vec[1] + matrix->vec[2] * vector->vec[2] + matrix->vec[3] * vector->vec[3];
    result.y = matrix->vec[4] * vector->vec[0] + matrix->vec[5] * vector->vec[1] + matrix->vec[6] * vector->vec[2] + matrix->vec[7] * vector->vec[3];
    result.z = matrix->vec[8] * vector->vec[0] + matrix->vec[9] * vector->vec[1] + matrix->vec[10] * vector->vec[2] + matrix->vec[11] * vector->vec[3];
    result.w = matrix->vec[12] * vector->vec[0] + matrix->vec[13] * vector->vec[1] + matrix->vec[14] * vector->vec[2] + matrix->vec[15] * vector->vec[3];

    PSEUDO_USE(steps);

    #if defined(__SSE4_2__)
        }
    #endif

    return result;
}

FORCE_INLINE
void mat4vec4_mult_sse_row_major(const v16_f32* __restrict matrix, const v4_f32* __restrict vector, v4_f32* __restrict result, MAYBE_UNUSED int32 steps = 4) NO_EXCEPT
{
    #if defined(__SSE4_2__)
        if (steps >= 4) {
            // Multiply and horizontal add (dot product)
            result->s_16 = _mm_set_ps(
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[3], vector->s_16, 0xF1)), // row3 · vec
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[2], vector->s_16, 0xF1)), // row2 · vec
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[1], vector->s_16, 0xF1)), // row1 · vec
                _mm_cvtss_f32(_mm_dp_ps(matrix->s_16[0], vector->s_16, 0xF1))  // row0 · vec
            );
        } else {
    #endif

    result->x = matrix->vec[0] * vector->vec[0] + matrix->vec[1] * vector->vec[1] + matrix->vec[2] * vector->vec[2] + matrix->vec[3] * vector->vec[3];
    result->y = matrix->vec[4] * vector->vec[0] + matrix->vec[5] * vector->vec[1] + matrix->vec[6] * vector->vec[2] + matrix->vec[7] * vector->vec[3];
    result->z = matrix->vec[8] * vector->vec[0] + matrix->vec[9] * vector->vec[1] + matrix->vec[10] * vector->vec[2] + matrix->vec[11] * vector->vec[3];
    result->w = matrix->vec[12] * vector->vec[0] + matrix->vec[13] * vector->vec[1] + matrix->vec[14] * vector->vec[2] + matrix->vec[15] * vector->vec[3];

    PSEUDO_USE(steps);

    #if defined(__SSE4_2__)
        }
    #endif
}

// x86 only (no runtime step size): only use them in code that is itself guarded by __SSE4_2__
#if defined(__SSE4_2__)
// @question could simple mul add sse be faster?
FORCE_INLINE
void mat4vec4_mult_sse_row_major(const f32* __restrict matrix, const f32* __restrict vector, f32* __restrict result) NO_EXCEPT
{
    __m128 vec = _mm_load_ps(vector);

    __m128 row0 = _mm_load_ps(&matrix[0]);
    __m128 row1 = _mm_load_ps(&matrix[4]);
    __m128 row2 = _mm_load_ps(&matrix[8]);
    __m128 row3 = _mm_load_ps(&matrix[12]);

    __m128 m0 = _mm_mul_ps(row0, vec);
    __m128 m1 = _mm_mul_ps(row1, vec);
    __m128 m2 = _mm_mul_ps(row2, vec);
    __m128 m3 = _mm_mul_ps(row3, vec);

    __m128 sum01 = _mm_hadd_ps(m0, m1);
    __m128 sum23 = _mm_hadd_ps(m2, m3);
    __m128 res = _mm_hadd_ps(sum01, sum23);

    _mm_store_ps(result, res);
}

// @question could simple mul add sse be faster?
FORCE_INLINE
void mat4vec4_mult_sse_row_major(const __m128* __restrict matrix, const __m128* __restrict vector, f32* __restrict result) NO_EXCEPT
{
    result[0] = _mm_cvtss_f32(_mm_dp_ps(matrix[0], *vector, 0xF1));
    result[1] = _mm_cvtss_f32(_mm_dp_ps(matrix[1], *vector, 0xF1));
    result[2] = _mm_cvtss_f32(_mm_dp_ps(matrix[2], *vector, 0xF1));
    result[3] = _mm_cvtss_f32(_mm_dp_ps(matrix[3], *vector, 0xF1));
}

// @question could simple mul add sse be faster?
FORCE_INLINE
void mat4vec4_mult_sse_row_major(const __m128* __restrict matrix, const __m128* __restrict vector, __m128* __restrict result) NO_EXCEPT
{
    result[0] = _mm_dp_ps(matrix[0], *vector, 0xF1);
    result[1] = _mm_dp_ps(matrix[1], *vector, 0xF1);
    result[2] = _mm_dp_ps(matrix[2], *vector, 0xF1);
    result[3] = _mm_dp_ps(matrix[3], *vector, 0xF1);
}
#endif

CONSTEXPR FORCE_INLINE
void mat4mat4_mult_row_major(const f32* __restrict a, const f32* __restrict b, f32* __restrict result) NO_EXCEPT
{
    result[0] = a[0] * b[0] + a[1] * b[4] + a[2] * b[8] + a[3] * b[12];
    result[1] = a[0] * b[1] + a[1] * b[5] + a[2] * b[9] + a[3] * b[13];
    result[2] = a[0] * b[2] + a[1] * b[6] + a[2] * b[10] + a[3] * b[14];
    result[3] = a[0] * b[3] + a[1] * b[7] + a[2] * b[11] + a[3] * b[15];

    result[4] = a[4] * b[0] + a[5] * b[4] + a[6] * b[8] + a[7] * b[12];
    result[5] = a[4] * b[1] + a[5] * b[5] + a[6] * b[9] + a[7] * b[13];
    result[6] = a[4] * b[2] + a[5] * b[6] + a[6] * b[10] + a[7] * b[14];
    result[7] = a[4] * b[3] + a[5] * b[7] + a[6] * b[11] + a[7] * b[15];

    result[8] = a[8] * b[0] + a[9] * b[4] + a[10] * b[8] + a[11] * b[12];
    result[9] = a[8] * b[1] + a[9] * b[5] + a[10] * b[9] + a[11] * b[13];
    result[10] = a[8] * b[2] + a[9] * b[6] + a[10] * b[10] + a[11] * b[14];
    result[11] = a[8] * b[3] + a[9] * b[7] + a[10] * b[11] + a[11] * b[15];

    result[12] = a[12] * b[0] + a[13] * b[4] + a[14] * b[8] + a[15] * b[12];
    result[13] = a[12] * b[1] + a[13] * b[5] + a[14] * b[9] + a[15] * b[13];
    result[14] = a[12] * b[2] + a[13] * b[6] + a[14] * b[10] + a[15] * b[14];
    result[15] = a[12] * b[3] + a[13] * b[7] + a[14] * b[11] + a[15] * b[15];
}

// Same result as mat4mat4_mult_row_major (result row i = sum a[i][k] * b row k)
// Uses unaligned loads/stores -> no alignment requirements
inline
void mat4mat4_mult_simd_row_major(const f32* __restrict a, const f32* __restrict b, f32* __restrict result, MAYBE_UNUSED int32 steps = 4) NO_EXCEPT
{
    #if defined(__ARM_NEON)
        if (steps >= 4) {
            const float32x4_t row0 = vld1q_f32(&b[0]);
            const float32x4_t row1 = vld1q_f32(&b[4]);
            const float32x4_t row2 = vld1q_f32(&b[8]);
            const float32x4_t row3 = vld1q_f32(&b[12]);

            for (int32 i = 0; i < 4; ++i) {
                float32x4_t r = vmulq_n_f32(row0, a[i * 4 + 0]);
                r = vfmaq_n_f32(r, row1, a[i * 4 + 1]);
                r = vfmaq_n_f32(r, row2, a[i * 4 + 2]);
                r = vfmaq_n_f32(r, row3, a[i * 4 + 3]);

                vst1q_f32(&result[i * 4], r);
            }

            return;
        }
    #elif defined(__SSE4_2__)
        // AVX2/AVX512 don't help: one row = 4 floats = 128 bit
        if (steps >= 4) {
            const __m128 row0 = _mm_loadu_ps(&b[0]);
            const __m128 row1 = _mm_loadu_ps(&b[4]);
            const __m128 row2 = _mm_loadu_ps(&b[8]);
            const __m128 row3 = _mm_loadu_ps(&b[12]);

            for (int32 i = 0; i < 4; ++i) {
                __m128 r = _mm_mul_ps(_mm_set1_ps(a[i * 4 + 0]), row0);

                #if defined(__AVX2__) || defined(__AVX512F__)
                    r = _mm_fmadd_ps(_mm_set1_ps(a[i * 4 + 1]), row1, r);
                    r = _mm_fmadd_ps(_mm_set1_ps(a[i * 4 + 2]), row2, r);
                    r = _mm_fmadd_ps(_mm_set1_ps(a[i * 4 + 3]), row3, r);
                #else
                    r = _mm_add_ps(r, _mm_mul_ps(_mm_set1_ps(a[i * 4 + 1]), row1));
                    r = _mm_add_ps(r, _mm_mul_ps(_mm_set1_ps(a[i * 4 + 2]), row2));
                    r = _mm_add_ps(r, _mm_mul_ps(_mm_set1_ps(a[i * 4 + 3]), row3));
                #endif

                _mm_storeu_ps(&result[i * 4], r);
            }

            return;
        }
    #endif

    mat4mat4_mult_row_major(a, b, result);
}

/**
 * 4x4 f64 matrix multiplication, same layout/result as mat4mat4_mult_row_major (result row i = sum a[i][k] * b row k)
 *
 * For column major matrices this calculates b * a, use mat4mat4_mult_f64 to get a * b
 * f64 is required if the matrices contain large world positions (e.g. inverse of a view projection)
 *
 * @param const f64*    a       Matrix
 * @param const f64*    b       Matrix
 * @param f64*          result  Result (must not be a or b)
 * @param int32         steps   SIMD step size in f32 lanes (8 = 256 bit -> 4 f64 per register)
 *
 * @return void
 */
inline
void mat4mat4_mult_f64_row_major(const f64* __restrict a, const f64* __restrict b, f64* __restrict result, MAYBE_UNUSED int32 steps = 4) NO_EXCEPT
{
    #if defined(__ARM_NEON)
        // 128 bit = 2 f64 -> one row = 2 registers
        if (steps >= 4) {
            float64x2_t row_lo[4];
            float64x2_t row_hi[4];
            for (int32 k = 0; k < 4; ++k) {
                row_lo[k] = vld1q_f64(&b[k * 4]);
                row_hi[k] = vld1q_f64(&b[k * 4 + 2]);
            }

            for (int32 i = 0; i < 4; ++i) {
                float64x2_t lo = vmulq_n_f64(row_lo[0], a[i * 4 + 0]);
                float64x2_t hi = vmulq_n_f64(row_hi[0], a[i * 4 + 0]);

                for (int32 k = 1; k < 4; ++k) {
                    lo = vfmaq_n_f64(lo, row_lo[k], a[i * 4 + k]);
                    hi = vfmaq_n_f64(hi, row_hi[k], a[i * 4 + k]);
                }

                vst1q_f64(&result[i * 4], lo);
                vst1q_f64(&result[i * 4 + 2], hi);
            }

            return;
        }
    #else
        // AVX512 doesn't help much (2 rows per register + shuffles) -> the AVX2 path is used
        #if defined(__AVX2__)
            if (steps >= 8) {
                const __m256d row0 = _mm256_loadu_pd(&b[0]);
                const __m256d row1 = _mm256_loadu_pd(&b[4]);
                const __m256d row2 = _mm256_loadu_pd(&b[8]);
                const __m256d row3 = _mm256_loadu_pd(&b[12]);

                for (int32 i = 0; i < 4; ++i) {
                    __m256d r = _mm256_mul_pd(_mm256_set1_pd(a[i * 4 + 0]), row0);

                    // All relevant AVX2 cpus support FMA
                    r = _mm256_fmadd_pd(_mm256_set1_pd(a[i * 4 + 1]), row1, r);
                    r = _mm256_fmadd_pd(_mm256_set1_pd(a[i * 4 + 2]), row2, r);
                    r = _mm256_fmadd_pd(_mm256_set1_pd(a[i * 4 + 3]), row3, r);

                    _mm256_storeu_pd(&result[i * 4], r);
                }

                return;
            }
        #endif

        #if defined(__SSE4_2__)
            // 128 bit = 2 f64 -> one row = 2 registers
            if (steps >= 4) {
                __m128d row_lo[4];
                __m128d row_hi[4];
                for (int32 k = 0; k < 4; ++k) {
                    row_lo[k] = _mm_loadu_pd(&b[k * 4]);
                    row_hi[k] = _mm_loadu_pd(&b[k * 4 + 2]);
                }

                for (int32 i = 0; i < 4; ++i) {
                    const __m128d s0 = _mm_set1_pd(a[i * 4 + 0]);
                    __m128d lo = _mm_mul_pd(s0, row_lo[0]);
                    __m128d hi = _mm_mul_pd(s0, row_hi[0]);

                    for (int32 k = 1; k < 4; ++k) {
                        const __m128d s = _mm_set1_pd(a[i * 4 + k]);
                        lo = _mm_add_pd(lo, _mm_mul_pd(s, row_lo[k]));
                        hi = _mm_add_pd(hi, _mm_mul_pd(s, row_hi[k]));
                    }

                    _mm_storeu_pd(&result[i * 4], lo);
                    _mm_storeu_pd(&result[i * 4 + 2], hi);
                }

                return;
            }
        #endif
    #endif

    for (int32 i = 0; i < 4; ++i) {
        for (int32 j = 0; j < 4; ++j) {
            result[i * 4 + j] = a[i * 4 + 0] * b[j]
                + a[i * 4 + 1] * b[4 + j]
                + a[i * 4 + 2] * b[8 + j]
                + a[i * 4 + 3] * b[12 + j];
        }
    }
}

/**
 * Inverse of a 4x4 f64 matrix (cofactors, works for row and column major)
 *
 * No SIMD version: the cofactors are mostly shuffles, it is only worth it for many matrices at once
 *
 * @param const f64*    m       Matrix
 * @param f64*          result  Inverse (must not be m)
 *
 * @return bool false if the matrix is singular (result is unchanged)
 */
CONSTEXPR inline
bool mat4_inverse_f64(const f64* __restrict m, f64* __restrict result) NO_EXCEPT
{
    f64 inv[16];

    inv[0] = m[5] * m[10] * m[15] - m[5] * m[11] * m[14] - m[9] * m[6] * m[15] + m[9] * m[7] * m[14] + m[13] * m[6] * m[11] - m[13] * m[7] * m[10];
    inv[4] = -m[4] * m[10] * m[15] + m[4] * m[11] * m[14] + m[8] * m[6] * m[15] - m[8] * m[7] * m[14] - m[12] * m[6] * m[11] + m[12] * m[7] * m[10];
    inv[8] = m[4] * m[9] * m[15] - m[4] * m[11] * m[13] - m[8] * m[5] * m[15] + m[8] * m[7] * m[13] + m[12] * m[5] * m[11] - m[12] * m[7] * m[9];
    inv[12] = -m[4] * m[9] * m[14] + m[4] * m[10] * m[13] + m[8] * m[5] * m[14] - m[8] * m[6] * m[13] - m[12] * m[5] * m[10] + m[12] * m[6] * m[9];
    inv[1] = -m[1] * m[10] * m[15] + m[1] * m[11] * m[14] + m[9] * m[2] * m[15] - m[9] * m[3] * m[14] - m[13] * m[2] * m[11] + m[13] * m[3] * m[10];
    inv[5] = m[0] * m[10] * m[15] - m[0] * m[11] * m[14] - m[8] * m[2] * m[15] + m[8] * m[3] * m[14] + m[12] * m[2] * m[11] - m[12] * m[3] * m[10];
    inv[9] = -m[0] * m[9] * m[15] + m[0] * m[11] * m[13] + m[8] * m[1] * m[15] - m[8] * m[3] * m[13] - m[12] * m[1] * m[11] + m[12] * m[3] * m[9];
    inv[13] = m[0] * m[9] * m[14] - m[0] * m[10] * m[13] - m[8] * m[1] * m[14] + m[8] * m[2] * m[13] + m[12] * m[1] * m[10] - m[12] * m[2] * m[9];
    inv[2] = m[1] * m[6] * m[15] - m[1] * m[7] * m[14] - m[5] * m[2] * m[15] + m[5] * m[3] * m[14] + m[13] * m[2] * m[7] - m[13] * m[3] * m[6];
    inv[6] = -m[0] * m[6] * m[15] + m[0] * m[7] * m[14] + m[4] * m[2] * m[15] - m[4] * m[3] * m[14] - m[12] * m[2] * m[7] + m[12] * m[3] * m[6];
    inv[10] = m[0] * m[5] * m[15] - m[0] * m[7] * m[13] - m[4] * m[1] * m[15] + m[4] * m[3] * m[13] + m[12] * m[1] * m[7] - m[12] * m[3] * m[5];
    inv[14] = -m[0] * m[5] * m[14] + m[0] * m[6] * m[13] + m[4] * m[1] * m[14] - m[4] * m[2] * m[13] - m[12] * m[1] * m[6] + m[12] * m[2] * m[5];
    inv[3] = -m[1] * m[6] * m[11] + m[1] * m[7] * m[10] + m[5] * m[2] * m[11] - m[5] * m[3] * m[10] - m[9] * m[2] * m[7] + m[9] * m[3] * m[6];
    inv[7] = m[0] * m[6] * m[11] - m[0] * m[7] * m[10] - m[4] * m[2] * m[11] + m[4] * m[3] * m[10] + m[8] * m[2] * m[7] - m[8] * m[3] * m[6];
    inv[11] = -m[0] * m[5] * m[11] + m[0] * m[7] * m[9] + m[4] * m[1] * m[11] - m[4] * m[3] * m[9] - m[8] * m[1] * m[7] + m[8] * m[3] * m[5];
    inv[15] = m[0] * m[5] * m[10] - m[0] * m[6] * m[9] - m[4] * m[1] * m[10] + m[4] * m[2] * m[9] + m[8] * m[1] * m[6] - m[8] * m[2] * m[5];

    const f64 det = m[0] * inv[0] + m[1] * inv[4] + m[2] * inv[8] + m[3] * inv[12];
    if (det == 0.0) {
        return false;
    }

    const f64 inv_det = 1.0 / det;
    for (int32 i = 0; i < 16; ++i) {
        result[i] = inv[i] * inv_det;
    }

    return true;
}

CONSTEXPR FORCE_INLINE
void mat4_frustum_sparse_rh(
    f32 matrix[16],
    f32 left, f32 right, f32 bottom, f32 top,
    f32 znear, f32 zfar
 ) NO_EXCEPT
{
    const f32 temp = 2.0f * znear;
    const f32 rl_delta = right - left;
    const f32 tb_delta = top - bottom;
    const f32 fn_delta = zfar - znear;

    matrix[0] = temp / rl_delta;
    //matrix[1] = 0.0f;
    //matrix[2] = 0.0f;
    //matrix[3] = 0.0f;

    //matrix[4] = 0.0f;
    matrix[5] = temp / tb_delta;
    //matrix[6] = 0.0f;
    //matrix[7] = 0.0f;

    matrix[8] = (right + left) / rl_delta;
    matrix[9] = (top + bottom) / tb_delta;
    matrix[10] = -(zfar + znear) / fn_delta;
    matrix[11] = -1.0f;

    //matrix[12] = 0.0f;
    //matrix[13] = 0.0f;
    matrix[14] = (-temp * zfar) / fn_delta;
    //matrix[15] = 0.0f;
}

CONSTEXPR FORCE_INLINE
void mat4_frustum_sparse_lh(
    f32 matrix[16],
    f32 left, f32 right, f32 bottom, f32 top,
    f32 znear, f32 zfar
 ) NO_EXCEPT
{
    const f32 temp = 2.0f * znear;
    const f32 rl_delta = right - left;
    const f32 tb_delta = top - bottom;
    const f32 fn_delta = zfar - znear;

    matrix[0] = temp / rl_delta;
    //matrix[1] = 0.0f;
    //matrix[2] = 0.0f;
    //matrix[3] = 0.0f;

    //matrix[4] = 0.0f;
    matrix[5] = temp / tb_delta;
    //matrix[6] = 0.0f;
    //matrix[7] = 0.0f;

    matrix[8] = (right + left) / rl_delta;
    matrix[9] = (top + bottom) / tb_delta;
    matrix[10] = (zfar + znear) / fn_delta;
    matrix[11] = 1.0f;

    //matrix[12] = 0.0f;
    //matrix[13] = 0.0f;
    matrix[14] = (temp * zfar) / fn_delta;
    //matrix[15] = 0.0f;
}

// fov needs to be in rad
FORCE_INLINE
void mat4_perspective_sparse_lh(
    f32 matrix[16], f32 fov, f32 aspect,
    f32 znear, f32 zfar
) NO_EXCEPT
{
    ASSERT_TRUE(znear > 0.0f);

    const f32 ymax = znear * tanf(fov * 0.5f);
    const f32 xmax = ymax * aspect;

    mat4_frustum_sparse_lh(matrix, -xmax, xmax, -ymax, ymax, znear, zfar);
}

FORCE_INLINE
void mat4_perspective_sparse_rh(
    f32 matrix[16], f32 fov, f32 aspect,
    f32 znear, f32 zfar
) NO_EXCEPT
{
    ASSERT_TRUE(znear > 0.0f);

    const f32 ymax = znear * tanf(fov * 0.5f);
    const f32 xmax = ymax * aspect;

    mat4_frustum_sparse_rh(matrix, -xmax, xmax, -ymax, ymax, znear, zfar);
}

CONSTEXPR FORCE_INLINE
void mat4_ortho_sparse_lh_row_major(
    f32 matrix[16],
    f32 left, f32 right, f32 bottom, f32 top,
    f32 znear, f32 zfar
) NO_EXCEPT
{
    const f32 rl_delta = right - left;
    const f32 tb_delta = top - bottom;
    const f32 fn_delta = zfar - znear;

    matrix[0] = 2.0f / rl_delta;
    //matrix[1] = 0.0f;
    //matrix[2] = 0.0f;
    matrix[3] = -(right + left) / rl_delta;

    //matrix[4] = 0.0f;
    matrix[5] = 2.0f / tb_delta;
    //matrix[6] = 0.0f;
    matrix[7] = -(top + bottom) / tb_delta;

    //matrix[8] = 0.0f;
    //matrix[9] = 0.0f;
    matrix[10] = 2.0f / fn_delta;
    matrix[11] = -(zfar + znear) / fn_delta;

    //matrix[12] = 0.0f;
    //matrix[13] = = 0.0f;
    //matrix[14] = 0.0f;
    matrix[15] = 1.0f;
}

CONSTEXPR FORCE_INLINE
void mat4_ortho_sparse_rh_opengl(
    f32 matrix[16],
    f32 left, f32 right, f32 bottom, f32 top,
    f32 znear, f32 zfar
) NO_EXCEPT
{
    const f32 rl_delta = right - left;
    const f32 tb_delta = top - bottom;
    const f32 fn_delta = zfar - znear;

    matrix[0] = 2.0f / rl_delta;
    //matrix[1] = 0.0f;
    //matrix[2] = 0.0f;
    //matrix[3] = 0.0f;

    //matrix[4] = 0.0f;
    matrix[5] = 2.0f / tb_delta;
    //matrix[6] = 0.0f;
    //matrix[7] = 0.0f;

    //matrix[8] = 0.0f;
    //matrix[9] = 0.0f;
    matrix[10] = 2.0f / fn_delta;
    //matrix[11] = 0.0f;

    matrix[12] = -(right + left) / rl_delta;
    matrix[13] = -(top + bottom) / tb_delta;
    matrix[14] = -(zfar + znear) / fn_delta;
    matrix[15] = 1.0f;
}

CONSTEXPR FORCE_INLINE
void mat4_ortho_sparse_rh_vulkan(
    f32 matrix[16],
    f32 left, f32 right, f32 bottom, f32 top,
    f32 znear, f32 zfar
) NO_EXCEPT
{
    const f32 rl_delta = right - left;
    const f32 tb_delta = top - bottom;
    const f32 fn_delta = zfar - znear;

    matrix[0] = 2.0f / rl_delta;
    //matrix[1] = 0.0f;
    //matrix[2] = 0.0f;
    //matrix[3] = 0.0f;

    //matrix[4] = 0.0f;
    matrix[5] = -2.0f / tb_delta;
    //matrix[6] = 0.0f;
    //matrix[7] = 0.0f;

    //matrix[8] = 0.0f;
    //matrix[9] = 0.0f;
    matrix[10] = 1.0f / fn_delta;
    //matrix[11] = 0.0f;

    matrix[12] = -(right + left) / rl_delta;
    matrix[13] = (top + bottom) / tb_delta;
    matrix[14] = -znear / fn_delta;
    matrix[15] = 1.0f;
}

CONSTEXPR FORCE_INLINE
void mat4_translate_row_major(f32 matrix[16], f32 dx, f32 dy, f32 dz) NO_EXCEPT
{
    matrix[3]  += matrix[0] * dx + matrix[1] * dy + matrix[2]  * dz;
    matrix[7]  += matrix[4] * dx + matrix[5] * dy + matrix[6]  * dz;
    matrix[11] += matrix[8] * dx + matrix[9] * dy + matrix[10] * dz;
    matrix[15] += matrix[12] * dx + matrix[13] * dy + matrix[14] * dz;
}

CONSTEXPR FORCE_INLINE
void mat4_translation_row_major(f32 matrix[16], f32 dx, f32 dy, f32 dz) NO_EXCEPT
{
    matrix[0]  = 1.0f;  matrix[1] = 0.0f; matrix[2]  = 0.0f;  matrix[3] = dx;
    matrix[4]  = 0.0f;  matrix[5] = 1.0f; matrix[6]  = 0.0f;  matrix[7] = dy;
    matrix[8]  = 0.0f;  matrix[9] = 0.0f; matrix[10] = 1.0f; matrix[11] = dz;
    matrix[12] = 0.0f; matrix[13] = 0.0f; matrix[14] = 0.0f; matrix[15] = 1.0f;
}

CONSTEXPR FORCE_INLINE
void mat4_translation_sparse_row_major(f32 matrix[16], f32 dx, f32 dy, f32 dz) NO_EXCEPT
{
    matrix[3] = dx;
    matrix[7] = dy;
    matrix[11] = dz;
}

CONSTEXPR FORCE_INLINE
void mat4_scale(f32 matrix[16], f32 dx, f32 dy, f32 dz) NO_EXCEPT
{
    matrix[0] = dx;    matrix[1] = 0.0f;  matrix[2] = 0.0f;  matrix[3] = 0.0f;
    matrix[4] = 0.0f;  matrix[5] = dy;    matrix[6] = 0.0f;  matrix[7] = 0.0f;
    matrix[8] = 0.0f;  matrix[9] = 0.0f;  matrix[10] = dz;   matrix[11] = 0.0f;
    matrix[12] = 0.0f; matrix[13] = 0.0f; matrix[14] = 0.0f; matrix[15] = 1.0f;
}

FORCE_INLINE CONSTEXPR
void mat4_scale_sparse(f32 matrix[16], f32 dx, f32 dy, f32 dz) NO_EXCEPT
{
    matrix[0] = dx;
    matrix[5] = dy;
    matrix[10] = dz;
}

FORCE_INLINE CONSTEXPR
void mat4_transpose(const f32* __restrict matrix, f32* __restrict transposed) NO_EXCEPT
{
    transposed[1] = matrix[4];
    transposed[2] = matrix[8];
    transposed[3] = matrix[12];
    transposed[4] = matrix[1];
    transposed[6] = matrix[9];
    transposed[7] = matrix[13];
    transposed[8] = matrix[2];
    transposed[9] = matrix[6];
    transposed[11] = matrix[14];
    transposed[12] = matrix[3];
    transposed[13] = matrix[7];
    transposed[14] = matrix[11];
}

FORCE_INLINE CONSTEXPR
void mat4_transpose(f32 matrix[16]) NO_EXCEPT
{
    f32 temp;

    temp = matrix[1];
    matrix[1] = matrix[4];
    matrix[4] = temp;

    temp = matrix[2];
    matrix[2] = matrix[8];
    matrix[8] = temp;

    temp = matrix[3];
    matrix[3] = matrix[12];
    matrix[12] = temp;

    temp = matrix[6];
    matrix[6] = matrix[9];
    matrix[9] = temp;

    temp = matrix[7];
    matrix[7] = matrix[13];
    matrix[13] = temp;

    temp = matrix[11];
    matrix[11] = matrix[14];
    matrix[14] = temp;
}

CONSTEXPR FORCE_INLINE
void mat3_transpose(const f32* __restrict matrix, f32* __restrict transposed) NO_EXCEPT
{
    transposed[1] = matrix[3];
    transposed[2] = matrix[6];
    transposed[3] = matrix[1];
    transposed[5] = matrix[7];
    transposed[6] = matrix[2];
    transposed[7] = matrix[5];
}

CONSTEXPR FORCE_INLINE
void mat3_transpose(f32 matrix[9]) NO_EXCEPT
{
    f32 temp;

    temp = matrix[1];
    matrix[1] = matrix[3];
    matrix[3] = temp;

    temp = matrix[2];
    matrix[2] = matrix[6];
    matrix[6] = temp;

    temp = matrix[5];
    matrix[5] = matrix[7];
    matrix[7] = temp;
}

CONSTEXPR FORCE_INLINE
void mat2_transpose(const f32* __restrict matrix, f32* __restrict transposed) NO_EXCEPT
{
    transposed[1] = matrix[2];
    transposed[2] = matrix[1];
}

CONSTEXPR FORCE_INLINE
void mat2_transpose(f32 matrix[4]) NO_EXCEPT
{
    const f32 temp = matrix[1];
    matrix[1] = matrix[2];
    matrix[2] = temp;
}

/////////////////////////////////////////////////////////////
// Column major (default convention, see top of the file)
/////////////////////////////////////////////////////////////

/**
 * Converts an affine 4x3 matrix (4 columns with 3 rows, no projection row) into a 4x4 matrix
 *
 * @param const f32*    matrix  4x3 (12 values)
 * @param f32*          result  4x4 (16 values)
 *
 * @return void
 */
CONSTEXPR FORCE_INLINE
void mat4_from_affine(const f32* const __restrict matrix, f32* const __restrict result) NO_EXCEPT
{
    result[0] = matrix[0];  result[1] = matrix[1];   result[2] = matrix[2];   result[3] = 0.0f;
    result[4] = matrix[3];  result[5] = matrix[4];   result[6] = matrix[5];   result[7] = 0.0f;
    result[8] = matrix[6];  result[9] = matrix[7];   result[10] = matrix[8];  result[11] = 0.0f;
    result[12] = matrix[9]; result[13] = matrix[10]; result[14] = matrix[11]; result[15] = 1.0f;
}

/**
 * Transforms a point (w = 1) with an affine 4x4 matrix
 *
 * @param const f32*    matrix  Matrix
 * @param const f32*    point   Point (3 values)
 * @param f32*          result  Transformed point (3 values, must not alias point)
 *
 * @return void
 */
CONSTEXPR FORCE_INLINE
void mat4_transform_point(
    const f32* const __restrict matrix,
    const f32* const __restrict point,
    f32* const __restrict result
) NO_EXCEPT
{
    for (int32 i = 0; i < 3; ++i) {
        result[i] = matrix[i] * point[0] + matrix[4 + i] * point[1] + matrix[8 + i] * point[2] + matrix[12 + i];
    }
}

/**
 * Largest axis scale of a 4x4 matrix (length of the longest basis vector)
 *
 * E.g. to scale a bounding sphere radius with the model matrix
 *
 * @param const f32* matrix Matrix
 *
 * @return f32
 */
inline
f32 mat4_scale_max(const f32* const matrix) NO_EXCEPT
{
    f32 scale = 0.0f;
    for (int32 c = 0; c < 3; ++c) {
        const f32* const axis = &matrix[c * 4];
        scale = oms_max(scale, axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]);
    }

    return sqrtf(scale);
}

/**
 * Rotation around an axis (Rodrigues)
 *
 * @param f32*  matrix  Result
 * @param f32   x       Axis x (axis must be normalized)
 * @param f32   y       Axis y
 * @param f32   z       Axis z
 * @param f32   angle   Angle in rad
 *
 * @return void
 */
inline
void mat4_rotation(f32 matrix[16], f32 x, f32 y, f32 z, f32 angle) NO_EXCEPT
{
    // Column major = transposed row major
    mat4_rotation_row_major(matrix, x, y, z, angle);
    mat4_transpose(matrix);
}

/**
 * Rotation around an axis through a point
 *
 * @param f32*      matrix  Result
 * @param v3_f32    pivot   Point
 * @param v3_f32    axis    Axis (normalized)
 * @param f32       angle   Angle in rad
 *
 * @return void
 */
inline
void mat4_rotation(f32 matrix[16], v3_f32 pivot, v3_f32 axis, f32 angle) NO_EXCEPT
{
    mat4_rotation(matrix, axis.x, axis.y, axis.z, angle);
    for (int32 i = 0; i < 3; ++i) {
        matrix[12 + i] = pivot.vec[i]
            - matrix[i] * pivot.x - matrix[4 + i] * pivot.y - matrix[8 + i] * pivot.z;
    }
}

/**
 * Rotation from euler angles (rad)
 *
 * @param f32*  matrix  Result
 * @param f32   pitch   Pitch
 * @param f32   yaw     Yaw
 * @param f32   roll    Roll
 *
 * @return void
 */
inline
void mat4_rotation(f32 matrix[16], f32 pitch, f32 yaw, f32 roll) NO_EXCEPT
{
    mat4_rotation_row_major(matrix, pitch, yaw, roll);
    mat4_transpose(matrix);
}

/**
 * result = M * v (3x3)
 *
 * @param const f32*    matrix  Matrix
 * @param const f32*    vector  Vector
 * @param f32*          result  Result (must not alias vector)
 *
 * @return void
 */
CONSTEXPR FORCE_INLINE
void mat3vec3_mult(const f32* __restrict matrix, const f32* __restrict vector, f32* __restrict result) NO_EXCEPT
{
    result[0] = matrix[0] * vector[0] + matrix[3] * vector[1] + matrix[6] * vector[2];
    result[1] = matrix[1] * vector[0] + matrix[4] * vector[1] + matrix[7] * vector[2];
    result[2] = matrix[2] * vector[0] + matrix[5] * vector[1] + matrix[8] * vector[2];
}

/**
 * result = M * v (4x4)
 *
 * Column major is the natural SIMD layout: result = column0 * v.x + column1 * v.y + column2 * v.z + column3 * v.w
 * (no horizontal adds/dot products)
 *
 * @param const f32*    matrix  Matrix
 * @param const f32*    vector  Vector
 * @param f32*          result  Result (must not alias vector)
 * @param int32         steps   SIMD step size
 *
 * @return void
 */
FORCE_INLINE
void mat4vec4_mult(
    const f32* __restrict matrix,
    const f32* __restrict vector,
    f32* __restrict result,
    MAYBE_UNUSED int32 steps = 4
) NO_EXCEPT
{
    #if defined(__ARM_NEON)
        if (steps >= 4) {
            float32x4_t r = vmulq_n_f32(vld1q_f32(&matrix[0]), vector[0]);
            r = vfmaq_n_f32(r, vld1q_f32(&matrix[4]), vector[1]);
            r = vfmaq_n_f32(r, vld1q_f32(&matrix[8]), vector[2]);
            r = vfmaq_n_f32(r, vld1q_f32(&matrix[12]), vector[3]);
            vst1q_f32(result, r);

            return;
        }
    #elif defined(__SSE4_2__)
        if (steps >= 4) {
            __m128 r = _mm_mul_ps(_mm_loadu_ps(&matrix[0]), _mm_set1_ps(vector[0]));

            #if defined(__AVX2__) || defined(__AVX512F__)
                r = _mm_fmadd_ps(_mm_loadu_ps(&matrix[4]), _mm_set1_ps(vector[1]), r);
                r = _mm_fmadd_ps(_mm_loadu_ps(&matrix[8]), _mm_set1_ps(vector[2]), r);
                r = _mm_fmadd_ps(_mm_loadu_ps(&matrix[12]), _mm_set1_ps(vector[3]), r);
            #else
                r = _mm_add_ps(r, _mm_mul_ps(_mm_loadu_ps(&matrix[4]), _mm_set1_ps(vector[1])));
                r = _mm_add_ps(r, _mm_mul_ps(_mm_loadu_ps(&matrix[8]), _mm_set1_ps(vector[2])));
                r = _mm_add_ps(r, _mm_mul_ps(_mm_loadu_ps(&matrix[12]), _mm_set1_ps(vector[3])));
            #endif

            _mm_storeu_ps(result, r);

            return;
        }
    #endif

    for (int32 i = 0; i < 4; ++i) {
        result[i] = matrix[i] * vector[0] + matrix[4 + i] * vector[1] + matrix[8 + i] * vector[2] + matrix[12 + i] * vector[3];
    }
}

FORCE_INLINE
void mat4vec4_mult(const v16_f32* __restrict matrix, const f32* __restrict vector, f32* __restrict result, MAYBE_UNUSED int32 steps = 4) NO_EXCEPT
{
    mat4vec4_mult(matrix->vec, vector, result, steps);
}

FORCE_INLINE
v4_f32 mat4vec4_mult(const f32* __restrict matrix, const f32* __restrict vector, MAYBE_UNUSED int32 steps = 4) NO_EXCEPT
{
    alignas(16) v4_f32 result;
    mat4vec4_mult(matrix, vector, result.vec, steps);

    return result;
}

FORCE_INLINE
v4_f32 mat4vec4_mult(const v16_f32* __restrict matrix, const v4_f32* __restrict vector, MAYBE_UNUSED int32 steps = 4) NO_EXCEPT
{
    alignas(16) v4_f32 result;
    mat4vec4_mult(matrix->vec, vector->vec, result.vec, steps);

    return result;
}

FORCE_INLINE
void mat4vec4_mult(const v16_f32* __restrict matrix, const v4_f32* __restrict vector, v4_f32* __restrict result, MAYBE_UNUSED int32 steps = 4) NO_EXCEPT
{
    mat4vec4_mult(matrix->vec, vector->vec, result->vec, steps);
}

FORCE_INLINE
void mat4vec4_mult(const v16_f32* __restrict matrix, const v4_f32* __restrict vector, f32* __restrict result, MAYBE_UNUSED int32 steps = 4) NO_EXCEPT
{
    mat4vec4_mult(matrix->vec, vector->vec, result, steps);
}

FORCE_INLINE
void mat4vec4_mult_scalar(const v16_f32* __restrict matrix, const v4_f32* __restrict vector, v4_f32* __restrict result) NO_EXCEPT
{
    mat4vec4_mult(matrix->vec, vector->vec, result->vec, 1);
}

FORCE_INLINE
v4_f32 mat4vec4_mult_sse(const v16_f32* __restrict matrix, const v4_f32* __restrict vector, MAYBE_UNUSED int32 steps = 4) NO_EXCEPT
{
    return mat4vec4_mult(matrix, vector, steps);
}

FORCE_INLINE
void mat4vec4_mult_sse(const v16_f32* __restrict matrix, const v4_f32* __restrict vector, v4_f32* __restrict result, MAYBE_UNUSED int32 steps = 4) NO_EXCEPT
{
    mat4vec4_mult(matrix->vec, vector->vec, result->vec, steps);
}

// x86 only (no runtime step size): only use them in code that is itself guarded by __SSE4_2__
#if defined(__SSE4_2__)
// matrix = 4 columns
FORCE_INLINE
__m128 mat4vec4_mult_sse(const __m128* __restrict matrix, __m128 vector) NO_EXCEPT
{
    __m128 r = _mm_mul_ps(matrix[0], _mm_shuffle_ps(vector, vector, _MM_SHUFFLE(0, 0, 0, 0)));
    r = _mm_add_ps(r, _mm_mul_ps(matrix[1], _mm_shuffle_ps(vector, vector, _MM_SHUFFLE(1, 1, 1, 1))));
    r = _mm_add_ps(r, _mm_mul_ps(matrix[2], _mm_shuffle_ps(vector, vector, _MM_SHUFFLE(2, 2, 2, 2))));
    r = _mm_add_ps(r, _mm_mul_ps(matrix[3], _mm_shuffle_ps(vector, vector, _MM_SHUFFLE(3, 3, 3, 3))));

    return r;
}

FORCE_INLINE
void mat4vec4_mult_sse(const f32* __restrict matrix, const f32* __restrict vector, f32* __restrict result) NO_EXCEPT
{
    mat4vec4_mult(matrix, vector, result, 4);
}

FORCE_INLINE
void mat4vec4_mult_sse(const __m128* __restrict matrix, const __m128* __restrict vector, f32* __restrict result) NO_EXCEPT
{
    _mm_storeu_ps(result, mat4vec4_mult_sse(matrix, *vector));
}

FORCE_INLINE
void mat4vec4_mult_sse(const __m128* __restrict matrix, const __m128* __restrict vector, __m128* __restrict result) NO_EXCEPT
{
    *result = mat4vec4_mult_sse(matrix, *vector);
}
#endif

/**
 * result = a * b (b is applied first)
 *
 * Column major a * b has the memory layout of the row major b * a -> the row major implementations are reused
 *
 * @param const f32*    a       Matrix
 * @param const f32*    b       Matrix
 * @param f32*          result  Result (must not alias a or b)
 *
 * @return void
 */
CONSTEXPR FORCE_INLINE
void mat4mat4_mult(const f32* __restrict a, const f32* __restrict b, f32* __restrict result) NO_EXCEPT
{
    mat4mat4_mult_row_major(b, a, result);
}

// SIMD version of mat4mat4_mult (result = a * b)
FORCE_INLINE
void mat4mat4_mult_simd(const f32* __restrict a, const f32* __restrict b, f32* __restrict result, MAYBE_UNUSED int32 steps = 4) NO_EXCEPT
{
    mat4mat4_mult_simd_row_major(b, a, result, steps);
}

/**
 * f64 version of mat4mat4_mult (result = a * b)
 *
 * f64 is required if the matrices contain large world positions (e.g. inverse of a view projection)
 *
 * @param const f64*    a       Matrix
 * @param const f64*    b       Matrix
 * @param f64*          result  Result (must not alias a or b)
 * @param int32         steps   SIMD step size in f32 lanes (8 = 256 bit -> 4 f64 per register)
 *
 * @return void
 */
FORCE_INLINE
void mat4mat4_mult_f64(const f64* __restrict a, const f64* __restrict b, f64* __restrict result, MAYBE_UNUSED int32 steps = 4) NO_EXCEPT
{
    mat4mat4_mult_f64_row_major(b, a, result, steps);
}

/**
 * Orthographic projection (left handed, depth [-1, 1])
 *
 * @param f32*  matrix  Result (only the non-zero entries are written)
 *
 * @return void
 */
CONSTEXPR FORCE_INLINE
void mat4_ortho_sparse_lh(
    f32 matrix[16],
    f32 left, f32 right, f32 bottom, f32 top,
    f32 znear, f32 zfar
) NO_EXCEPT
{
    const f32 rl_delta = right - left;
    const f32 tb_delta = top - bottom;
    const f32 fn_delta = zfar - znear;

    matrix[0] = 2.0f / rl_delta;
    matrix[5] = 2.0f / tb_delta;
    matrix[10] = 2.0f / fn_delta;

    matrix[12] = -(right + left) / rl_delta;
    matrix[13] = -(top + bottom) / tb_delta;
    matrix[14] = -(zfar + znear) / fn_delta;
    matrix[15] = 1.0f;
}

/**
 * matrix = matrix * translation
 *
 * @return void
 */
CONSTEXPR FORCE_INLINE
void mat4_translate(f32 matrix[16], f32 dx, f32 dy, f32 dz) NO_EXCEPT
{
    for (int32 r = 0; r < 4; ++r) {
        matrix[12 + r] += matrix[r] * dx + matrix[4 + r] * dy + matrix[8 + r] * dz;
    }
}

CONSTEXPR FORCE_INLINE
void mat4_translation(f32 matrix[16], f32 dx, f32 dy, f32 dz) NO_EXCEPT
{
    matrix[0] = 1.0f;  matrix[1] = 0.0f;  matrix[2] = 0.0f;  matrix[3] = 0.0f;
    matrix[4] = 0.0f;  matrix[5] = 1.0f;  matrix[6] = 0.0f;  matrix[7] = 0.0f;
    matrix[8] = 0.0f;  matrix[9] = 0.0f;  matrix[10] = 1.0f; matrix[11] = 0.0f;
    matrix[12] = dx;   matrix[13] = dy;   matrix[14] = dz;   matrix[15] = 1.0f;
}

// Expects the identity matrix
CONSTEXPR FORCE_INLINE
void mat4_translation_sparse(f32 matrix[16], f32 dx, f32 dy, f32 dz) NO_EXCEPT
{
    matrix[12] = dx;
    matrix[13] = dy;
    matrix[14] = dz;
}

/**
 * Inverse of an affine 4x4 matrix (rotation * scale + translation, last row = 0 0 0 1)
 *
 * Cheaper than a general inverse. A singular matrix (det = 0) results in a zero 3x3 part.
 *
 * @param const f32*    matrix  Matrix
 * @param f32*          result  Inverse (must not alias matrix)
 *
 * @return void
 */
CONSTEXPR inline
void mat4_inverse_affine(const f32* const __restrict matrix, f32* const __restrict result) NO_EXCEPT
{
    const f32 a = matrix[0], b = matrix[4], c = matrix[8];
    const f32 d = matrix[1], e = matrix[5], f = matrix[9];
    const f32 g = matrix[2], h = matrix[6], i = matrix[10];

    const f32 det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    const f32 inv_det = det != 0.0f ? 1.0f / det : 0.0f;

    result[0] = (e * i - f * h) * inv_det;
    result[4] = (c * h - b * i) * inv_det;
    result[8] = (b * f - c * e) * inv_det;
    result[1] = (f * g - d * i) * inv_det;
    result[5] = (a * i - c * g) * inv_det;
    result[9] = (c * d - a * f) * inv_det;
    result[2] = (d * h - e * g) * inv_det;
    result[6] = (b * g - a * h) * inv_det;
    result[10] = (a * e - b * d) * inv_det;

    result[12] = -(result[0] * matrix[12] + result[4] * matrix[13] + result[8] * matrix[14]);
    result[13] = -(result[1] * matrix[12] + result[5] * matrix[13] + result[9] * matrix[14]);
    result[14] = -(result[2] * matrix[12] + result[6] * matrix[13] + result[10] * matrix[14]);

    result[3] = 0.0f;
    result[7] = 0.0f;
    result[11] = 0.0f;
    result[15] = 1.0f;
}

inline
void vec3_normal(
    v3_f32* __restrict normal,
    const v3_f32* __restrict a, const v3_f32* __restrict b, const v3_f32* __restrict c
) NO_EXCEPT
{
    // Calculate two edges of the triangle
    const v3_f32 edge1 = {
        b->x - a->x,
        b->y - a->y,
        b->z - a->z
    };
    const v3_f32 edge2 = {
        c->x - a->x,
        c->y - a->y,
        c->z - a->z
    };

    vec3_cross(normal, &edge1, &edge2);
    vec3_normalize(normal);
}

inline
v3_f32 vec3_normal(
    const v3_f32& a, const v3_f32& b, const v3_f32& c
) NO_EXCEPT
{
    // Calculate two edges of the triangle
    const v3_f32 edge1 = {
        b.x - a.x,
        b.y - a.y,
        b.z - a.z
    };
    const v3_f32 edge2 = {
        c.x - a.x,
        c.y - a.y,
        c.z - a.z
    };

    return vec3_cross_normalized(edge1, edge2);
}

FORCE_INLINE
void vec3_barycenter(
    v3_f32* __restrict barycenter,
    const v3_f32* __restrict a, const v3_f32* __restrict b, const v3_f32* __restrict c
) NO_EXCEPT
{
    barycenter->x = (a->x + b->x + c->x) / 3.0f;
    barycenter->y = (a->y + b->y + c->y) / 3.0f;
    barycenter->z = (a->z + b->z + c->z) / 3.0f;
}

CONSTEXPR FORCE_INLINE
v3_f32 vec3_barycenter(
    const v3_f32& a, const v3_f32& b, const v3_f32& c
) NO_EXCEPT
{
    return {
        (a.x + b.x + c.x) / 3.0f,
        (a.y + b.y + c.y) / 3.0f,
        (a.z + b.z + c.z) / 3.0f
    };
}

inline
v4_f32 vec4_load(f32 a[4], MAYBE_UNUSED int32 steps = 4) {
    v4_f32 result;

    #if defined(__SSE4_2__)
        if (steps >= 4) {
            result.s_16 = _mm_load_ps(a);
        } else {
    #endif

    result.ref = a;
    PSEUDO_USE(steps);

    #if defined(__SSE4_2__)
        }
    #endif

    return result;
}

inline
v4_f32 vec4_store(const v4_f32& vec, MAYBE_UNUSED int32 steps = 4) {
    #if defined(__SSE4_2__)
        if (steps >= 4) {
            alignas(16) v4_f32 result;
            _mm_store_ps(result.vec, vec.s_16);

            return result;
        } else {
    #endif

    PSEUDO_USE(steps);
    return vec;

    #if defined(__SSE4_2__)
        }
    #endif
}

inline
v16_f32 mat4_load(const f32 a[16], MAYBE_UNUSED int32 steps = 4) {
    v16_f32 result;

    #if defined(__SSE4_2__)
        if (steps >= 4) {
            result.s_16[0] = _mm_load_ps(&a[0]);
            result.s_16[1] = _mm_load_ps(&a[4]);
            result.s_16[2] = _mm_load_ps(&a[8]);
            result.s_16[3] = _mm_load_ps(&a[12]);
        } else {
    #endif

    memcpy(result.vec, a, sizeof(f32) * 16);
    //result.ref = a;
    PSEUDO_USE(steps);

    #if defined(__SSE4_2__)
        }
    #endif

    return result;
}

// Compile time scale matrix (diagonal -> layout independent)
CONSTEVAL Array<f32, 16> mat4_scaled(f32 x, f32 y, f32 z) {
    Array<f32, 16> m{0};
    mat4_identity_sparse(m.data);
    mat4_scale_sparse(m.data, x, y, z);

    return m;
}

#endif