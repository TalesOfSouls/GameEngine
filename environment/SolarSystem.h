/**
 * N-body simulation of the twin-star horseshoe system
 *
 * Bodies: binary star (A = G type, B = K type), our planet (main world) + moon, larger co-orbital planet (Neptune-like)
 * Our planet and the larger planet share an orbit around the binary and move on horseshoe orbits relative to each other
 * (like Saturn's moons Janus and Epimetheus, we are Epimetheus)
 *
 * Units: AU, years, solar masses -> G = 4 * pi^2. 3D motion, x/y = orbital plane of the stars and our planet, z = orbit normal
 *
 * The moon orbit and the orbit of the larger planet are inclined relative to our orbit (real 3D physics),
 * otherwise all bodies would move on the same sky path as the stars
 *
 * The physics runs with a fixed time step (deterministic, 4th order symplectic integrator)
 * The update thread advances the simulation and creates the sky data for the render thread
 * from the point of view of the map
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENVIRONMENT_SOLAR_SYSTEM_H
#define COMS_ENVIRONMENT_SOLAR_SYSTEM_H

#include "../stdlib/Stdlib.h"
#include "../math/matrix/Matrix.h"
#include "../color/ColorSpace.h"
#include <math.h>

#define SOLAR_PI 3.14159265358979323846
#define SOLAR_G (4.0 * SOLAR_PI * SOLAR_PI)
#define SOLAR_EARTH_MASS 3.003e-6
#define SOLAR_DAY (1.0 / 365.25)
#define SOLAR_KM_PER_AU 1.495978707e8

// System parameters
#define SOLAR_MASS_A 1.0
#define SOLAR_MASS_B 0.6
#define SOLAR_MASS_MAIN (1.0 * SOLAR_EARTH_MASS)
#define SOLAR_MASS_BIG (17.0 * SOLAR_EARTH_MASS)
#define SOLAR_MASS_MOON (0.0123 * SOLAR_EARTH_MASS)

// Star separation [AU]
#define SOLAR_BINARY_DISTANCE 0.15

// Shared planet orbit [AU]
#define SOLAR_PLANET_ORBIT 1.063

// (a_main - a_big) / a0 when the planets are opposite
#define SOLAR_PLANET_OFFSET 0.0171

#define SOLAR_MOON_DISTANCE (384400.0 / SOLAR_KM_PER_AU)

#define SOLAR_MASS_STARS (SOLAR_MASS_A + SOLAR_MASS_B)
#define SOLAR_MASS_PAIR (SOLAR_MASS_MAIN + SOLAR_MASS_BIG)
#define SOLAR_MASS_WORLD (SOLAR_MASS_MAIN + SOLAR_MASS_MOON)

// Fixed physics step [years]
#define SOLAR_DT (0.25 * SOLAR_DAY)

// Max. physics steps per update, protects against a spiral of death at very high simulation speeds
#define SOLAR_MAX_STEPS_PER_UPDATE 4096

// Radii [AU]
#define SOLAR_RADIUS_A (696000.0 / SOLAR_KM_PER_AU)
// Star B: K dwarf with 0.6 solar masses -> ~0.65 solar radii, ~0.12 solar luminosities, ~4400 K
#define SOLAR_RADIUS_B (452000.0 / SOLAR_KM_PER_AU)
#define SOLAR_RADIUS_MAIN (6371.0 / SOLAR_KM_PER_AU)
#define SOLAR_RADIUS_MOON (1737.0 / SOLAR_KM_PER_AU)
#define SOLAR_RADIUS_BIG (24622.0 / SOLAR_KM_PER_AU)

// The stars are drawn larger than their true size, otherwise they look tiny next to the scaled moon/planet
#define SOLAR_STAR_VISUAL_SCALE 3.0

// Luminosity [solar luminosities]
#define SOLAR_LUMINOSITY_A 1.0
#define SOLAR_LUMINOSITY_B 0.12

// Rings of the larger planet in planet radii
#define SOLAR_RING_INNER 1.25f
#define SOLAR_RING_OUTER 2.4f

// Ring/rotation axis tilt of the larger planet relative to the orbit normal
#define SOLAR_RING_TILT 0.47
#define SOLAR_RING_AZIMUTH 0.7

// Sidereal rotation period of our planet [days] (no axial tilt, the map is on the equator)
#define SOLAR_SIDEREAL_DAY 0.99726

// Rotation angle at t = 0, the map starts in the morning
#define SOLAR_ROTATION_START (2.0 * SOLAR_PI / 3.0)

// Aurora: the time is divided into blocks, every block has the chance to contain an aurora event
// Half of the events happen during the day (invisible) -> ~1 visible aurora every 10 days
#define SOLAR_AURORA_BLOCK_HOURS 6.0
#define SOLAR_AURORA_CHANCE 0.05

// Max. simulation speed (simulated seconds per real second) = 1 year per second
#define SOLAR_SPEED_MAX (365.25 * 86400.0)

// Max. visual scale of the larger planet and the moon
#define SOLAR_PLANET_SCALE_MAX 150.0f
#define SOLAR_MOON_SCALE_MAX 10.0f

// Inclination of the moon orbit relative to our orbit (initial value, it changes with the physics)
#define SOLAR_MOON_INCLINATION (5.1 * SOLAR_PI / 180.0)
#define SOLAR_MOON_NODE 0.0

// Inclination of the orbit of the larger planet relative to our orbit (initial value)
#define SOLAR_BIG_INCLINATION (4.0 * SOLAR_PI / 180.0)
#define SOLAR_BIG_NODE 1.0

enum SolarBody : int32 {
    SOLAR_BODY_STAR_A,
    SOLAR_BODY_STAR_B,
    SOLAR_BODY_MAIN,
    SOLAR_BODY_BIG,
    SOLAR_BODY_MOON,
    SOLAR_BODY_COUNT
};

static const f64 SOLAR_MASS[SOLAR_BODY_COUNT] = {
    SOLAR_MASS_A, SOLAR_MASS_B, SOLAR_MASS_MAIN, SOLAR_MASS_BIG, SOLAR_MASS_MOON
};

/**
 * Tilts a vector of the orbital plane by an inclination around the line of nodes
 *
 * @param v3_f64   a           Vector in the orbital plane
 * @param f64       inclination Inclination [rad]
 * @param f64       node        Line of nodes (angle in the x/y plane)
 *
 * @return v3_f64
 */
FORCE_INLINE
v3_f64 solar_incline(v3_f64 a, f64 inclination, f64 node) NO_EXCEPT
{
    // Rotate the line of nodes onto the x axis, rotate around x, rotate back
    return vec3_rot_z(vec3_rot_x(vec3_rot_z(a, -node), inclination), node);
}

/**
 * Returns the inclination and ascending node of an orbit
 *
 * @param v3_f64   p           Relative position
 * @param v3_f64   v           Relative velocity
 * @param f64*      inclination Output inclination
 * @param f64*      node        Output ascending node
 *
 * @return void
 */
FORCE_INLINE
void solar_orbit_plane(v3_f64 p, v3_f64 v, f64* inclination, f64* node) NO_EXCEPT
{
    const v3_f64 h = vec3_cross(p, v);
    *inclination = atan2(sqrt(h.x * h.x + h.y * h.y), h.z);
    *node = atan2(h.x, -h.y);
}

/**
 * Wraps an angle into [0, 2pi)
 *
 * @param f64 a Angle [rad]
 *
 * @return f64
 */
FORCE_INLINE
f64 solar_wrap_2pi(f64 a) NO_EXCEPT
{
    a = fmod(a, 2.0 * SOLAR_PI);

    return a < 0.0 ? a + 2.0 * SOLAR_PI : a;
}

/**
 * Returns the circular speed around the binary
 *
 * Includes the quadrupole correction of the binary.
 *
 * @param f64 r Orbit radius
 * @param f64 m Orbiting mass
 *
 * @return f64
 */
FORCE_INLINE
f64 solar_circular_speed(f64 r, f64 m) NO_EXCEPT
{
    const f64 q = SOLAR_MASS_A * SOLAR_MASS_B / (SOLAR_MASS_STARS * SOLAR_MASS_STARS);
    const f64 b = SOLAR_BINARY_DISTANCE / r;

    return sqrt(SOLAR_G * (SOLAR_MASS_STARS + m) / r * (1.0 + 0.75 * q * b * b));
}

struct SolarState {
    v3_f64 p[SOLAR_BODY_COUNT];
    v3_f64 v[SOLAR_BODY_COUNT];

    // Time since the loop start [years]
    f64 t;
};

/**
 * Reference configuration
 *
 * The phase angles allow us to re-seed the system without visible jumps:
 * stars, planet pair and moon keep their current orientation, only the accumulated drift is removed
 *
 * @param SolarState*   s                   State to fill
 * @param f64           phi_stars           Initial star angle
 * @param f64           phi_planets         Initial planet angle
 * @param f64           phi_moon            Initial moon angle
 * @param f64           main_inclination    Inclination of our orbit
 * @param f64           main_node           Node of our orbit
 * @param f64           big_inclination     Inclination of the larger planet's orbit
 * @param f64           big_node            Node of the larger planet's orbit
 * @param f64           moon_inclination    Inclination of the moon orbit
 * @param f64           moon_node           Node of the moon orbit
 *
 * @return void
 */
inline
void solar_state_create(
    SolarState* const s,
    f64 phi_stars, f64 phi_planets, f64 phi_moon,
    f64 main_inclination, f64 main_node,
    f64 big_inclination, f64 big_node,
    f64 moon_inclination, f64 moon_node
) NO_EXCEPT
{
    // Stars
    const f64 vb = sqrt(SOLAR_G * SOLAR_MASS_STARS / SOLAR_BINARY_DISTANCE);
    s->p[SOLAR_BODY_STAR_A] = vec3_rot_z(v3_f64{ SOLAR_MASS_B / SOLAR_MASS_STARS * SOLAR_BINARY_DISTANCE, 0.0 }, phi_stars);
    s->v[SOLAR_BODY_STAR_A] = vec3_rot_z(v3_f64{ 0.0, SOLAR_MASS_B / SOLAR_MASS_STARS * vb }, phi_stars);
    s->p[SOLAR_BODY_STAR_B] = vec3_rot_z(v3_f64{ -SOLAR_MASS_A / SOLAR_MASS_STARS * SOLAR_BINARY_DISTANCE, 0.0 }, phi_stars);
    s->v[SOLAR_BODY_STAR_B] = vec3_rot_z(v3_f64{ 0.0, -SOLAR_MASS_A / SOLAR_MASS_STARS * vb }, phi_stars);

    // Planets: opposite each other, the lighter world takes most of the offset
    const f64 r_main = SOLAR_PLANET_ORBIT * (1.0 + SOLAR_PLANET_OFFSET * SOLAR_MASS_BIG / SOLAR_MASS_PAIR);
    const f64 r_big = SOLAR_PLANET_ORBIT * (1.0 - SOLAR_PLANET_OFFSET * SOLAR_MASS_MAIN / SOLAR_MASS_PAIR);
    const v3_f64 p_world = solar_incline(vec3_rot_z(v3_f64{ r_main, 0.0 }, phi_planets), main_inclination, main_node);
    const v3_f64 v_world = solar_incline(vec3_rot_z(v3_f64{ 0.0, solar_circular_speed(r_main, SOLAR_MASS_WORLD) }, phi_planets), main_inclination, main_node);
    s->p[SOLAR_BODY_BIG] = solar_incline(vec3_rot_z(v3_f64{ -r_big, 0.0 }, phi_planets), big_inclination, big_node);
    s->v[SOLAR_BODY_BIG] = solar_incline(vec3_rot_z(v3_f64{ 0.0, -solar_circular_speed(r_big, SOLAR_MASS_BIG) }, phi_planets), big_inclination, big_node);

    // Moon around the main world (shared centre of mass)
    const f64 vm = sqrt(SOLAR_G * SOLAR_MASS_WORLD / SOLAR_MOON_DISTANCE);
    const v3_f64 dp = solar_incline(vec3_rot_z(v3_f64{ SOLAR_MOON_DISTANCE, 0.0 }, phi_moon), moon_inclination, moon_node);
    const v3_f64 dv = solar_incline(vec3_rot_z(v3_f64{ 0.0, vm }, phi_moon), moon_inclination, moon_node);
    s->p[SOLAR_BODY_MAIN] = vec3_sub(p_world, vec3_mul(dp, SOLAR_MASS_MOON / SOLAR_MASS_WORLD));
    s->v[SOLAR_BODY_MAIN] = vec3_sub(v_world, vec3_mul(dv, SOLAR_MASS_MOON / SOLAR_MASS_WORLD));
    s->p[SOLAR_BODY_MOON] = vec3_add(p_world, vec3_mul(dp, SOLAR_MASS_MAIN / SOLAR_MASS_WORLD));
    s->v[SOLAR_BODY_MOON] = vec3_add(v_world, vec3_mul(dv, SOLAR_MASS_MAIN / SOLAR_MASS_WORLD));

    // System barycentre at rest at the origin
    v3_f64 p = { 0.0, 0.0, 0.0 };
    v3_f64 v = { 0.0, 0.0, 0.0 };
    f64 m = 0.0;
    for (int32 i = 0; i < SOLAR_BODY_COUNT; ++i) {
        p = vec3_add(p, vec3_mul(s->p[i], SOLAR_MASS[i]));
        v = vec3_add(v, vec3_mul(s->v[i], SOLAR_MASS[i]));
        m += SOLAR_MASS[i];
    }

    for (int32 i = 0; i < SOLAR_BODY_COUNT; ++i) {
        s->p[i] = vec3_sub(s->p[i], vec3_mul(p, 1.0 / m));
        s->v[i] = vec3_sub(s->v[i], vec3_mul(v, 1.0 / m));
    }

    s->t = 0.0;
}

/**
 * Computes the gravitational acceleration of all bodies
 *
 * a_i = sum_j G m_j (r_j - r_i) / |r_j - r_i|^3
 *
 * @param const v3_f64*    p   Positions
 * @param v3_f64*          a   Output accelerations
 *
 * @return void
 */
static inline
void solar_acceleration(const v3_f64* const __restrict p, v3_f64* const __restrict a) NO_EXCEPT
{
    for (int32 i = 0; i < SOLAR_BODY_COUNT; ++i) {
        a[i] = { 0.0, 0.0, 0.0 };
    }

    for (int32 i = 0; i < SOLAR_BODY_COUNT; ++i) {
        for (int32 j = i + 1; j < SOLAR_BODY_COUNT; ++j) {
            const v3_f64 d = vec3_sub(p[j], p[i]);
            const f64 r2 = d.x * d.x + d.y * d.y + d.z * d.z;
            const f64 inv = 1.0 / (r2 * sqrt(r2));

            a[i] = vec3_add(a[i], vec3_mul(d, SOLAR_G * SOLAR_MASS[j] * inv));
            a[j] = vec3_sub(a[j], vec3_mul(d, SOLAR_G * SOLAR_MASS[i] * inv));
        }
    }
}

/**
 * Advances the state by one 4th-order symplectic step
 *
 * The step is fixed, so the simulation is fully deterministic.
 *
 * @param SolarState*   s   State
 * @param f64           dt  Step [years]
 *
 * @return void
 */
inline
void solar_state_step(SolarState* const s, f64 dt) NO_EXCEPT
{
    const f64 w1 = 1.0 / (2.0 - cbrt(2.0));
    const f64 w0 = 1.0 - 2.0 * w1;
    const f64 c[4] = { w1 / 2.0, (w0 + w1) / 2.0, (w0 + w1) / 2.0, w1 / 2.0 };
    const f64 d[3] = { w1, w0, w1 };

    v3_f64 a[SOLAR_BODY_COUNT];
    for (int32 k = 0; k < 4; ++k) {
        for (int32 i = 0; i < SOLAR_BODY_COUNT; ++i) {
            s->p[i] = vec3_add(s->p[i], vec3_mul(s->v[i], c[k] * dt));
        }

        if (k == 3) {
            break;
        }

        solar_acceleration(s->p, a);
        for (int32 i = 0; i < SOLAR_BODY_COUNT; ++i) {
            s->v[i] = vec3_add(s->v[i], vec3_mul(a[i], d[k] * dt));
        }
    }

    s->t += dt;
}

/**
 * Returns the barycentre of the main world and the moon
 *
 * @param const SolarState* s State
 *
 * @return v3_f64
 */
FORCE_INLINE
v3_f64 solar_world_centre(const SolarState* const s) NO_EXCEPT
{
    return vec3_mul(
        vec3_add(vec3_mul(s->p[SOLAR_BODY_MAIN], SOLAR_MASS_MAIN), vec3_mul(s->p[SOLAR_BODY_MOON], SOLAR_MASS_MOON)),
        1.0 / SOLAR_MASS_WORLD
    );
}

/**
 * Simulation with loop detection
 *
 * One full horseshoe cycle is complete when the planets are exactly opposite again
 * (theta crosses 180 deg while decreasing, as at t = 0).
 * At that moment the planets are re-seeded, so the loops don't drift apart.
 * To avoid a visible jump the reset is hidden by rotating the display frame by the planets' current angle
 * (the physics itself always starts at angle 0).
 * The stars and the moon keep their current state (relative to their partner), the larger planet keeps its orbital plane.
 *
 * The display frame is the inertial frame of the background stars
 */
struct SolarSystem {
    SolarState s;

    f64 prev_theta;

    // Time since the start (including the not yet simulated remainder) [years]
    f64 total_time;

    // Not yet simulated time [years], < SOLAR_DT
    f64 accumulator;

    // Rotation applied to the physics frame -> display (star) frame
    f64 display_rot;

    int32 loops;

    // Length of the last completed loop [years]
    f64 loop_length;

    // Positions in the display frame before and after the last step (for interpolation)
    v3_f64 display_prev[SOLAR_BODY_COUNT];
    v3_f64 display_cur[SOLAR_BODY_COUNT];

    // Simulated seconds per real second (0 = paused)
    f64 speed;

    // Visual scale of the larger planet and the moon (the physics is not affected)
    f32 planet_scale;
    f32 moon_scale;
};

/**
 * Updates the display frame positions of all bodies
 *
 * @param SolarSystem*  sys Solar system
 * @param v3_f64*      out Output positions
 *
 * @return void
 */
static inline
void solar_system_display_update(SolarSystem* const sys, v3_f64* const out) NO_EXCEPT
{
    for (int32 i = 0; i < SOLAR_BODY_COUNT; ++i) {
        out[i] = vec3_rot_z(sys->s.p[i], sys->display_rot);
    }
}

/**
 * Initializes the solar system
 *
 * @param SolarSystem*  sys             Solar system
 * @param f64           speed           Simulated seconds per real second
 * @param f32           planet_scale    Visual scale of the larger planet
 * @param f32           moon_scale      Visual scale of the moon
 *
 * @return void
 */
inline
void solar_system_init(SolarSystem* const sys, f64 speed, f32 planet_scale, f32 moon_scale) NO_EXCEPT
{
    solar_state_create(
        &sys->s, 0.0, 0.0, 0.0,
        0.0, 0.0,
        SOLAR_BIG_INCLINATION, SOLAR_BIG_NODE,
        SOLAR_MOON_INCLINATION, SOLAR_MOON_NODE
    );
    sys->prev_theta = SOLAR_PI;
    sys->total_time = 0.0;
    sys->accumulator = 0.0;
    sys->display_rot = 0.0;
    sys->loops = 0;
    sys->loop_length = 0.0;
    sys->speed = speed;
    sys->planet_scale = planet_scale;
    sys->moon_scale = moon_scale;

    solar_system_display_update(sys, sys->display_cur);
    solar_system_display_update(sys, sys->display_prev);
}

/**
 * Advances the physics by one fixed step and handles the horseshoe loop
 *
 * @param SolarSystem* sys Solar system
 *
 * @return void
 */
static inline
void solar_system_step(SolarSystem* const sys) NO_EXCEPT
{
    for (int32 i = 0; i < SOLAR_BODY_COUNT; ++i) {
        sys->display_prev[i] = sys->display_cur[i];
    }

    SolarState* const s = &sys->s;
    solar_state_step(s, SOLAR_DT);

    const f64 theta = solar_wrap_2pi(vec3_atan2(solar_world_centre(s)) - vec3_atan2(s->p[SOLAR_BODY_BIG]));
    const bool crossed = sys->prev_theta > SOLAR_PI && theta <= SOLAR_PI && s->t > 20.0;
    sys->prev_theta = theta;

    if (crossed) {
        const f64 phi = vec3_atan2(solar_world_centre(s));

        // State that is kept (rotated into the new physics frame)
        const v3_f64 star_p = vec3_rot_z(vec3_sub(s->p[SOLAR_BODY_STAR_A], s->p[SOLAR_BODY_STAR_B]), -phi);
        const v3_f64 star_v = vec3_rot_z(vec3_sub(s->v[SOLAR_BODY_STAR_A], s->v[SOLAR_BODY_STAR_B]), -phi);
        const v3_f64 moon_p = vec3_rot_z(vec3_sub(s->p[SOLAR_BODY_MOON], s->p[SOLAR_BODY_MAIN]), -phi);
        const v3_f64 moon_v = vec3_rot_z(vec3_sub(s->v[SOLAR_BODY_MOON], s->v[SOLAR_BODY_MAIN]), -phi);

        // The orbital planes change slowly (the planets perturb each other), they are kept as well
        const v3_f64 world_p_old = solar_world_centre(s);
        const v3_f64 world_v_old = vec3_mul(vec3_add(vec3_mul(s->v[SOLAR_BODY_MAIN], SOLAR_MASS_MAIN), vec3_mul(s->v[SOLAR_BODY_MOON], SOLAR_MASS_MOON)), 1.0 / SOLAR_MASS_WORLD);

        f64 main_inclination;
        f64 main_node;
        solar_orbit_plane(world_p_old, world_v_old, &main_inclination, &main_node);

        f64 big_inclination;
        f64 big_node;
        solar_orbit_plane(s->p[SOLAR_BODY_BIG], s->v[SOLAR_BODY_BIG], &big_inclination, &big_node);

        sys->loop_length = s->t;
        sys->display_rot = solar_wrap_2pi(sys->display_rot + phi);

        // Re-seed the planets
        solar_state_create(s, 0.0, 0.0, 0.0, main_inclination, main_node - phi, big_inclination, big_node - phi, 0.0, 0.0);

        // Stars around their common centre of mass
        const v3_f64 star_cm_p = vec3_mul(vec3_add(vec3_mul(s->p[SOLAR_BODY_STAR_A], SOLAR_MASS_A), vec3_mul(s->p[SOLAR_BODY_STAR_B], SOLAR_MASS_B)), 1.0 / SOLAR_MASS_STARS);
        const v3_f64 star_cm_v = vec3_mul(vec3_add(vec3_mul(s->v[SOLAR_BODY_STAR_A], SOLAR_MASS_A), vec3_mul(s->v[SOLAR_BODY_STAR_B], SOLAR_MASS_B)), 1.0 / SOLAR_MASS_STARS);
        s->p[SOLAR_BODY_STAR_A] = vec3_add(star_cm_p, vec3_mul(star_p, SOLAR_MASS_B / SOLAR_MASS_STARS));
        s->v[SOLAR_BODY_STAR_A] = vec3_add(star_cm_v, vec3_mul(star_v, SOLAR_MASS_B / SOLAR_MASS_STARS));
        s->p[SOLAR_BODY_STAR_B] = vec3_sub(star_cm_p, vec3_mul(star_p, SOLAR_MASS_A / SOLAR_MASS_STARS));
        s->v[SOLAR_BODY_STAR_B] = vec3_sub(star_cm_v, vec3_mul(star_v, SOLAR_MASS_A / SOLAR_MASS_STARS));

        // Moon around our planet
        const v3_f64 world_p = solar_world_centre(s);
        const v3_f64 world_v = vec3_mul(vec3_add(vec3_mul(s->v[SOLAR_BODY_MAIN], SOLAR_MASS_MAIN), vec3_mul(s->v[SOLAR_BODY_MOON], SOLAR_MASS_MOON)), 1.0 / SOLAR_MASS_WORLD);
        s->p[SOLAR_BODY_MAIN] = vec3_sub(world_p, vec3_mul(moon_p, SOLAR_MASS_MOON / SOLAR_MASS_WORLD));
        s->v[SOLAR_BODY_MAIN] = vec3_sub(world_v, vec3_mul(moon_v, SOLAR_MASS_MOON / SOLAR_MASS_WORLD));
        s->p[SOLAR_BODY_MOON] = vec3_add(world_p, vec3_mul(moon_p, SOLAR_MASS_MAIN / SOLAR_MASS_WORLD));
        s->v[SOLAR_BODY_MOON] = vec3_add(world_v, vec3_mul(moon_v, SOLAR_MASS_MAIN / SOLAR_MASS_WORLD));

        sys->prev_theta = SOLAR_PI;
        ++sys->loops;
    }

    solar_system_display_update(sys, sys->display_cur);
}

/**
 * Advances the simulation
 *
 * @param SolarSystem*  sys Solar system
 * @param f64           dt  Real time [s]
 *
 * @return void
 */
inline
void solar_system_update(SolarSystem* const sys, f64 dt) NO_EXCEPT
{
    const f64 sim_dt = dt * sys->speed / (365.25 * 86400.0);
    sys->total_time += sim_dt;
    sys->accumulator += sim_dt;

    int32 steps = 0;
    while (sys->accumulator >= SOLAR_DT && steps < SOLAR_MAX_STEPS_PER_UPDATE) {
        solar_system_step(sys);
        sys->accumulator -= SOLAR_DT;
        ++steps;
    }

    // Too slow -> we drop the remaining time instead of falling behind more and more
    if (sys->accumulator >= SOLAR_DT) {
        sys->total_time -= sys->accumulator - SOLAR_DT * 0.999;
        sys->accumulator = SOLAR_DT * 0.999;
    }
}

/**
 * Returns the interpolated position of a body in the display frame
 *
 * The rendered state is one step behind the physics (prev -> cur).
 *
 * @param const SolarSystem*    sys     Solar system
 * @param int32                 body    SolarBody
 *
 * @return v3_f64
 */
FORCE_INLINE
v3_f64 solar_system_position(const SolarSystem* const sys, int32 body) NO_EXCEPT
{
    const f64 alpha = sys->accumulator / SOLAR_DT;
    const v3_f64 a = sys->display_prev[body];
    const v3_f64 b = sys->display_cur[body];

    return { a.x + (b.x - a.x) * alpha, a.y + (b.y - a.y) * alpha, a.z + (b.z - a.z) * alpha };
}

/**
 * Returns the time of the rendered state [years]
 *
 * @param const SolarSystem* sys Solar system
 *
 * @return f64
 */
FORCE_INLINE
f64 solar_system_render_time(const SolarSystem* const sys) NO_EXCEPT
{
    return sys->total_time - SOLAR_DT;
}

// Sky data for the render thread
////////////////////////////////////////

/**
 * Everything the renderer needs for the sky and the terrain lighting
 * All directions are unit vectors in the world (map) frame: x = east, y = up, z = south
 *
 * sky (vec4 array of the sky shader):
 *      0: star A direction, angular radius [rad]
 *      1: star A color * intensity, visibility (0 - 1, eclipses)
 *      2: star B direction, angular radius
 *      3: star B color * intensity, visibility
 *      4: moon direction, angular radius
 *      5: moon -> star A direction, intensity at the moon (0 = lunar eclipse)
 *      6: moon -> star B direction, intensity at the moon
 *      7: larger planet direction, angular radius (incl. visual scale)
 *      8: larger planet -> star A direction, intensity
 *      9: larger planet -> star B direction, intensity
 *      10: ring normal (= rotation axis of the larger planet), ring inner radius [planet radii]
 *      11: ring outer radius [planet radii], daylight (0 - 1), 1 = star A is closer than star B, -
 *      12: horizon color, -
 *      13: zenith color, -
 *      14: sunset color, -
 *      15: aurora strength (0 - 1), aurora animation time [hours], -, -
 *
 * star_rotation: column major mat3, world direction -> star (display) frame direction
 *
 * lights (vec4 array of the voxel shader):
 *      0: star A direction, -
 *      1: star A radiance (color * intensity * visibility), -
 *      2: star B direction, -
 *      3: star B radiance, -
 *      4: ambient light, -
 *      5: fog color, -
 */
struct SolarSkyData {
    // 0 = not filled yet
    uint32 valid;

    // Local solar time of the primary star (A) for the HUD clock
    // 0 = midnight, 0.25 = sunrise, 0.5 = noon, 0.75 = sunset
    f32 day_fraction;

    // Combined daylight of both stars (0..1), including eclipses
    f32 daylight;

    f32 sky[16][4];
    f32 star_rotation[9];
    f32 lights[6][4];
};

/**
 * Returns a smooth 0..1 transition between two edges
 *
 * @param f64   edge0   Lower edge
 * @param f64   edge1   Upper edge
 * @param f64   x       Value
 *
 * @return f64
 */
FORCE_INLINE
f64 solar_smoothstep(f64 edge0, f64 edge1, f64 x) NO_EXCEPT
{
    f64 t = (x - edge0) / (edge1 - edge0);
    t = t < 0.0 ? 0.0 : (t > 1.0 ? 1.0 : t);

    return t * t * (3.0 - 2.0 * t);
}

/**
 * Returns the angle between two unit vectors
 *
 * Precise for small angles.
 *
 * @param v3_f64 a First unit vector
 * @param v3_f64 b Second unit vector
 *
 * @return f64 Angle [rad]
 */
FORCE_INLINE
f64 solar_v3_angle(v3_f64 a, v3_f64 b) NO_EXCEPT
{
    const v3_f64 c = vec3_cross(a, b);

    return atan2(sqrt(vec3_dot(c, c)), vec3_dot(a, b));
}

/**
 * Fraction of the light disc (radius r_light) that is covered by the occluder disc (radius r_occluder)
 * d = angular distance of the disc centres, all values in radians
 *
 * @param f64   r_light     Angular radius of the light disc
 * @param f64   r_occluder  Angular radius of the occluder disc
 * @param f64   d           Angular distance of the disc centres
 *
 * @return f64 Covered fraction 0..1
 */
static inline
f64 solar_disc_overlap(f64 r_light, f64 r_occluder, f64 d) NO_EXCEPT
{
    if (d >= r_light + r_occluder) {
        return 0.0;
    }

    if (d <= fabs(r_occluder - r_light)) {
        return r_occluder >= r_light
            ? 1.0
            : (r_occluder * r_occluder) / (r_light * r_light);
    }

    const f64 r1 = r_light * r_light;
    const f64 r2 = r_occluder * r_occluder;
    const f64 a1 = r1 * acos(oms_clamp((d * d + r1 - r2) / (2.0 * d * r_light), -1.0, 1.0));
    const f64 a2 = r2 * acos(oms_clamp((d * d + r2 - r1) / (2.0 * d * r_occluder), -1.0, 1.0));
    const f64 a3 = 0.5 * sqrt(oms_max((-d + r_light + r_occluder) * (d + r_light - r_occluder) * (d - r_light + r_occluder) * (d + r_light + r_occluder), 0.0));

    return oms_clamp<f64>((a1 + a2 - a3) / (SOLAR_PI * r1), 0.0, 1.0);
}

struct SolarViewBody {
    // Direction in the display frame
    v3_f64 dir;
    f64 distance;
    f64 angular_radius;
};

/**
 * Returns the view data of a body
 *
 * @param v3_f64   from    Observer position
 * @param v3_f64   to      Body position
 * @param f64       radius  Body radius
 *
 * @return SolarViewBody
 */
static inline
SolarViewBody solar_view_body(v3_f64 from, v3_f64 to, f64 radius) NO_EXCEPT
{
    const v3_f64 d = vec3_sub(to, from);
    const f64 distance = sqrt(d.x * d.x + d.y * d.y + d.z * d.z);

    SolarViewBody body;
    body.dir = { d.x / distance, d.y / distance, d.z / distance };
    body.distance = distance;
    body.angular_radius = asin(oms_min(radius / distance, 1.0));

    return body;
}

/**
 * Returns how much of the light is visible from the observer
 *
 * The occluder only blocks the light if it is closer than the light.
 *
 * @param const SolarViewBody*  light       Light body
 * @param const SolarViewBody*  occluder    Occluding body
 *
 * @return f64 Visible fraction 0..1
 */
static inline
f64 solar_light_visibility(const SolarViewBody* light, const SolarViewBody* occluder) NO_EXCEPT
{
    if (occluder->distance >= light->distance) {
        return 1.0;
    }

    return 1.0 - solar_disc_overlap(
        light->angular_radius,
        occluder->angular_radius,
        solar_v3_angle(light->dir, occluder->dir)
    );
}

/**
 * Returns a hash of a value
 *
 * @param uint32 x Value
 *
 * @return uint32
 */
FORCE_INLINE
uint32 solar_hash(uint32 x) NO_EXCEPT
{
    x ^= x >> 16;
    x *= 0x7FEB352DU;
    x ^= x >> 15;
    x *= 0x846CA68BU;
    x ^= x >> 16;

    return x;
}

/**
 * Returns the aurora strength (0 - 1) at a time
 *
 * Deterministic: the time is divided into blocks and every block has a chance to
 * contain an aurora event.
 *
 * @param f64 t_days Time [days]
 *
 * @return f64
 */
static inline
f64 solar_aurora_strength(f64 t_days) NO_EXCEPT
{
    const f64 blocks = t_days * 24.0 / SOLAR_AURORA_BLOCK_HOURS;
    const f64 block = floor(blocks);
    const uint32 h = solar_hash((uint32) (int64) block);

    if ((f64) (h & 0xFFFF) / 65535.0 >= SOLAR_AURORA_CHANCE) {
        return 0.0;
    }

    // Fades in and out within the block, the intensity varies between events
    const f64 envelope = sin(SOLAR_PI * (blocks - block));
    const f64 intensity = 0.55 + 0.45 * (f64) (solar_hash(h) & 0xFFFF) / 65535.0;

    return envelope * envelope * intensity;
}

/**
 * Stores a vector and a fourth value in a vec4
 *
 * @param f32*      out Output vec4
 * @param v3_f64   v   Vector
 * @param f64       w   Fourth value
 *
 * @return void
 */
static inline
void solar_store(f32* const out, v3_f64 v, f64 w) NO_EXCEPT
{
    out[0] = (f32) v.x;
    out[1] = (f32) v.y;
    out[2] = (f32) v.z;
    out[3] = (f32) w;
}

/**
 * Stores a color in a vec4
 *
 * @param f32*  out     Output vec4
 * @param f64   r       Red
 * @param f64   g       Green
 * @param f64   b       Blue
 * @param f64   scale   Color scale
 * @param f64   w       Fourth value
 *
 * @return void
 */
static inline
void solar_store_color(f32* const out, f64 r, f64 g, f64 b, f64 scale, f64 w) NO_EXCEPT
{
    out[0] = (f32) (r * scale);
    out[1] = (f32) (g * scale);
    out[2] = (f32) (b * scale);
    out[3] = (f32) w;
}

/**
 * Stores a display referred (sRGB) color as a linear light color
 *
 * The terrain shader lights in linear light, therefore the light colors have to be converted.
 * The sky shader is still authored in display space,
 * it decodes its result to linear at the end of the shader.
 *
 * @param f32*  out     Output vec4
 * @param f64   r       Red
 * @param f64   g       Green
 * @param f64   b       Blue
 * @param f64   scale   Color scale
 * @param f64   w       Fourth value
 *
 * @return void
 */
static inline
void solar_store_color_linear(f32* const out, f64 r, f64 g, f64 b, f64 scale, f64 w) NO_EXCEPT
{
    out[0] = srgb_to_linear((f32) (r * scale));
    out[1] = srgb_to_linear((f32) (g * scale));
    out[2] = srgb_to_linear((f32) (b * scale));
    out[3] = (f32) w;
}

/**
 * Creates the sky data from the point of view of the map
 *
 * Our planet has no axial tilt and the map is on the equator:
 *      rotation axis = orbit normal (z of the display frame)
 *      up    = (cos a, sin a, 0)
 *      east  = (-sin a, cos a, 0)
 *      north = (0, 0, 1)
 * World frame: x = east, y = up, z = south (-z = north)
 *
 * @param const SolarSystem*    sys Solar system
 * @param SolarSkyData*         out Output sky data
 *
 * @return void
 */
inline
void solar_system_sky(const SolarSystem* const sys, SolarSkyData* const out) NO_EXCEPT
{
    // The rendered state is one physics step behind -> + SOLAR_DT,
    // otherwise the start rotation would be off by one step
    const f64 t_days = (solar_system_render_time(sys) + SOLAR_DT) * 365.25;
    const f64 rotation = solar_wrap_2pi(2.0 * SOLAR_PI * t_days / SOLAR_SIDEREAL_DAY + SOLAR_ROTATION_START);

    f64 sin_rotation;
    f64 cos_rotation;
    SINCOS(rotation, sin_rotation, cos_rotation);

    const v3_f64 up = { cos_rotation, sin_rotation, 0.0 };
    const v3_f64 east = { -sin_rotation, cos_rotation, 0.0 };
    const v3_f64 south = { 0.0, 0.0, -1.0 };

    v3_f64 pos[SOLAR_BODY_COUNT];
    for (int32 i = 0; i < SOLAR_BODY_COUNT; ++i) {
        pos[i] = solar_system_position(sys, i);
    }

    // The observer stands on the surface of our planet (relevant for the moon parallax)
    const v3_f64 observer = {
        pos[SOLAR_BODY_MAIN].x + SOLAR_RADIUS_MAIN * up.x,
        pos[SOLAR_BODY_MAIN].y + SOLAR_RADIUS_MAIN * up.y,
        pos[SOLAR_BODY_MAIN].z + SOLAR_RADIUS_MAIN * up.z
    };

    // display frame -> world frame
    #define SOLAR_TO_WORLD(v) v3_f64{ vec3_dot((v), east), vec3_dot((v), up), vec3_dot((v), south) }

    const f64 planet_scale = sys->planet_scale;

    const SolarViewBody star_a = solar_view_body(observer, pos[SOLAR_BODY_STAR_A], SOLAR_RADIUS_A * SOLAR_STAR_VISUAL_SCALE);
    const SolarViewBody star_b = solar_view_body(observer, pos[SOLAR_BODY_STAR_B], SOLAR_RADIUS_B * SOLAR_STAR_VISUAL_SCALE);
    const SolarViewBody moon = solar_view_body(observer, pos[SOLAR_BODY_MOON], SOLAR_RADIUS_MOON * sys->moon_scale);
    const SolarViewBody big = solar_view_body(observer, pos[SOLAR_BODY_BIG], SOLAR_RADIUS_BIG * planet_scale);

    // Eclipses (the closer star can cover the other one, the moon can cover both)
    const f64 vis_a = solar_light_visibility(&star_a, &star_b)
        * solar_light_visibility(&star_a, &moon)
        * solar_light_visibility(&star_a, &big);
    const f64 vis_b = solar_light_visibility(&star_b, &star_a)
        * solar_light_visibility(&star_b, &moon)
        * solar_light_visibility(&star_b, &big);

    // Intensity relative to star A at the mean orbit distance
    const f64 norm = SOLAR_PLANET_ORBIT * SOLAR_PLANET_ORBIT;
    const f64 intensity_a = SOLAR_LUMINOSITY_A * norm / (star_a.distance * star_a.distance);
    const f64 intensity_b = SOLAR_LUMINOSITY_B * norm / (star_b.distance * star_b.distance);

    // Lighting of the moon (our planet can cover the stars -> lunar eclipse)
    const SolarViewBody moon_a = solar_view_body(pos[SOLAR_BODY_MOON], pos[SOLAR_BODY_STAR_A], SOLAR_RADIUS_A);
    const SolarViewBody moon_b = solar_view_body(pos[SOLAR_BODY_MOON], pos[SOLAR_BODY_STAR_B], SOLAR_RADIUS_B);
    const SolarViewBody moon_main = solar_view_body(pos[SOLAR_BODY_MOON], pos[SOLAR_BODY_MAIN], SOLAR_RADIUS_MAIN);
    const f64 moon_light_a = SOLAR_LUMINOSITY_A * norm / (moon_a.distance * moon_a.distance)
        * solar_light_visibility(&moon_a, &moon_main);
    const f64 moon_light_b = SOLAR_LUMINOSITY_B * norm / (moon_b.distance * moon_b.distance)
        * solar_light_visibility(&moon_b, &moon_main);

    // Lighting of the larger planet
    const SolarViewBody big_a = solar_view_body(pos[SOLAR_BODY_BIG], pos[SOLAR_BODY_STAR_A], SOLAR_RADIUS_A);
    const SolarViewBody big_b = solar_view_body(pos[SOLAR_BODY_BIG], pos[SOLAR_BODY_STAR_B], SOLAR_RADIUS_B);
    const f64 big_light_a = SOLAR_LUMINOSITY_A * norm / (big_a.distance * big_a.distance);
    const f64 big_light_b = SOLAR_LUMINOSITY_B * norm / (big_b.distance * big_b.distance);

    // Ring normal, fixed in the star frame
    const v3_f64 ring_normal = {
        sin(SOLAR_RING_TILT) * cos(SOLAR_RING_AZIMUTH),
        sin(SOLAR_RING_TILT) * sin(SOLAR_RING_AZIMUTH),
        cos(SOLAR_RING_TILT)
    };

    const v3_f64 dir_a = SOLAR_TO_WORLD(star_a.dir);
    const v3_f64 dir_b = SOLAR_TO_WORLD(star_b.dir);

    // Star colors (A = G type, B = K type)
    // Black body colors: A ~5800 K, B ~4400 K
    const f64 color_a[3] = { 1.0, 0.96, 0.91 };
    const f64 color_b[3] = { 1.0, 0.76, 0.55 };

    // Daylight
    const f64 day_a = intensity_a * vis_a * solar_smoothstep(-0.18, 0.12, dir_a.y);
    const f64 day_b = intensity_b * vis_b * solar_smoothstep(-0.18, 0.12, dir_b.y);
    const f64 daylight = oms_clamp<f64>(day_a + day_b, 0.0, 1.0);

    // Sunset = a star close to the horizon
    const f64 sunset_a = intensity_a * vis_a * (1.0 - solar_smoothstep(0.0, 0.35, fabs(dir_a.y))) * solar_smoothstep(-0.25, 0.0, dir_a.y);
    const f64 sunset_b = intensity_b * vis_b * (1.0 - solar_smoothstep(0.0, 0.35, fabs(dir_b.y))) * solar_smoothstep(-0.25, 0.0, dir_b.y);
    const f64 sunset = oms_clamp<f64>(sunset_a + sunset_b, 0.0, 1.0);

    // Sky colors
    const f64 night_horizon[3] = { 0.012, 0.016, 0.03 };
    const f64 night_zenith[3] = { 0.004, 0.006, 0.016 };
    const f64 day_horizon[3] = { 0.62, 0.74, 0.90 };
    const f64 day_zenith[3] = { 0.20, 0.42, 0.85 };
    const f64 sunset_color[3] = { 1.0, 0.45, 0.18 };

    f64 horizon[3];
    f64 zenith[3];
    for (int32 i = 0; i < 3; ++i) {
        horizon[i] = night_horizon[i] + (day_horizon[i] - night_horizon[i]) * daylight;
        horizon[i] += (sunset_color[i] - horizon[i]) * sunset * 0.45;

        zenith[i] = night_zenith[i] + (day_zenith[i] - night_zenith[i]) * daylight;
    }

    // Sky shader data
    f32 (*sky)[4] = out->sky;
    memset(out->sky, 0, sizeof(out->sky));

    solar_store(sky[0], dir_a, star_a.angular_radius);
    solar_store_color(sky[1], color_a[0], color_a[1], color_a[2], intensity_a, vis_a);
    solar_store(sky[2], dir_b, star_b.angular_radius);
    solar_store_color(sky[3], color_b[0], color_b[1], color_b[2], intensity_b, vis_b);

    solar_store(sky[4], SOLAR_TO_WORLD(moon.dir), moon.angular_radius);
    solar_store(sky[5], SOLAR_TO_WORLD(moon_a.dir), moon_light_a);
    solar_store(sky[6], SOLAR_TO_WORLD(moon_b.dir), moon_light_b);

    solar_store(sky[7], SOLAR_TO_WORLD(big.dir), big.angular_radius);
    solar_store(sky[8], SOLAR_TO_WORLD(big_a.dir), big_light_a);
    solar_store(sky[9], SOLAR_TO_WORLD(big_b.dir), big_light_b);
    solar_store(sky[10], SOLAR_TO_WORLD(ring_normal), SOLAR_RING_INNER);

    sky[11][0] = SOLAR_RING_OUTER;
    sky[11][1] = (f32) daylight;
    sky[11][2] = star_a.distance < star_b.distance ? 1.0f : 0.0f;

    solar_store_color(sky[12], horizon[0], horizon[1], horizon[2], 1.0, 0.0);
    solar_store_color(sky[13], zenith[0], zenith[1], zenith[2], 1.0, 0.0);
    solar_store_color(sky[14], sunset_color[0], sunset_color[1], sunset_color[2], 1.0, sunset);

    const f64 aurora = solar_aurora_strength(t_days);
    sky[15][0] = (f32) aurora;
    sky[15][1] = (f32) fmod(t_days * 24.0, 10000.0);

    // world -> star frame = transpose(display -> world), column major
    // The columns of the transposed matrix are the rows of the display -> world matrix (east, up, south)
    out->star_rotation[0] = (f32) east.x;
    out->star_rotation[1] = (f32) east.y;
    out->star_rotation[2] = (f32) east.z;
    out->star_rotation[3] = (f32) up.x;
    out->star_rotation[4] = (f32) up.y;
    out->star_rotation[5] = (f32) up.z;
    out->star_rotation[6] = (f32) south.x;
    out->star_rotation[7] = (f32) south.y;
    out->star_rotation[8] = (f32) south.z;

    // Terrain lighting, the direct light fades out when the star sets
    const f64 direct_a = intensity_a * vis_a * solar_smoothstep(-0.02, 0.06, dir_a.y);
    const f64 direct_b = intensity_b * vis_b * solar_smoothstep(-0.02, 0.06, dir_b.y);

    // Low stars are redder (longer path through the atmosphere)
    const f64 red_a = 1.0 - solar_smoothstep(0.0, 0.3, dir_a.y);
    const f64 red_b = 1.0 - solar_smoothstep(0.0, 0.3, dir_b.y);

    memset(out->lights, 0, sizeof(out->lights));
    solar_store(out->lights[0], dir_a, 0.0);
    solar_store_color_linear(
        out->lights[1],
        color_a[0], color_a[1] * (1.0 - 0.35 * red_a), color_a[2] * (1.0 - 0.6 * red_a),
        direct_a, 0.0
    );
    solar_store(out->lights[2], dir_b, 0.0);
    solar_store_color_linear(
        out->lights[3],
        color_b[0], color_b[1] * (1.0 - 0.35 * red_b), color_b[2] * (1.0 - 0.6 * red_b),
        direct_b, 0.0
    );

    // Ambient = sky light + a bit of moon light at night
    const v3_f64 moon_world = SOLAR_TO_WORLD(moon.dir);
    const v3_f64 moon_light_world = SOLAR_TO_WORLD(moon_a.dir);
    const f64 moon_phase = 0.5 * (1.0 - vec3_dot(moon_world, moon_light_world));
    const f64 moon_ambient = 0.05 * moon_phase * moon_light_a * solar_smoothstep(-0.05, 0.1, moon_world.y);

    for (int32 i = 0; i < 3; ++i) {
        f64 ambient = 0.03 + zenith[i] * 0.45 + horizon[i] * 0.25
            + moon_ambient * (i == 2 ? 1.2 : 1.0);

        // Green light of the aurora at night
        const f64 aurora_light[3] = { 0.015, 0.07, 0.035 };
        ambient += aurora_light[i] * aurora * (1.0 - daylight);

        // The values above are display referred, the voxel shader lights in linear light
        out->lights[4][i] = srgb_to_linear((f32) ambient);
        out->lights[5][i] = srgb_to_linear((f32) horizon[i]);
    }

    #undef SOLAR_TO_WORLD

    // Local solar time of the primary star (A) for the HUD clock.
    // dir_a is already in the map frame (x = east, y = up), so this is the
    // same direction that drives the sky. The clock therefore follows the
    // simulation speed, pauses and the binary orbit instead of wall time.
    const f64 hour_angle = atan2(dir_a.x, dir_a.y);
    f64 day_fraction = 0.5 - hour_angle / (2.0 * SOLAR_PI);
    day_fraction -= floor(day_fraction);

    out->day_fraction = (f32) day_fraction;
    out->daylight = (f32) daylight;
    out->valid = 1;
}

#endif
