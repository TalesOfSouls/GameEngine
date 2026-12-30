/**
 * Weather simulation (update thread)
 *
 * The settings (on/off + strength per type) come from the simulation window.
 * The current values fade towards the settings, everything else is derived from them.
 * The types are independent: a type never switches on/strengthens another one
 * (e.g. rain doesn't create clouds or fog, a storm doesn't create wind or clouds).
 * Some types only modify another type if that one is active (storm: gusts of the wind, darker clouds).
 *      - wind + gusts, cloud drift, lightning (storm), tornado movement, waterspout placement (open water)
 *      - light/fog changes of the terrain
 *      - data for the sky shader (clouds, haze, flash) and the weather pass (particles, funnels, bolt)
 *        (weather.vs)
 *
 * Units: world units (1 voxel = VOXEL_WORLD_SIZE), seconds of real time (the weather doesn't follow the
 * simulation speed of the solar system, otherwise the rain would fall in fast motion)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ENVIRONMENT_WEATHER_H
#define COMS_ENVIRONMENT_WEATHER_H

#include "../stdlib/Stdlib.h"
#include "../color/ColorSpace.h"
#include "../entity/voxel/VoxelWorld.h"
#include "SolarSystem.h"
#include <math.h>

enum WeatherType : byte {
    WEATHER_RAIN,
    WEATHER_SNOW,
    WEATHER_HAIL,
    WEATHER_CLOUDS,
    WEATHER_FOG,
    WEATHER_WIND,
    WEATHER_STORM,
    WEATHER_TORNADO,
    WEATHER_WATERSPOUT,
    WEATHER_DUST_STORM,

    WEATHER_TYPE_SIZE
};

// Sea level (world units, the same surface as the sea)
#define WEATHER_SEA_LEVEL (((f32) VOXEL_WORLD_WATER_LEVEL + 0.5f) * VOXEL_WORLD_SIZE)

// Cloud layer: height above the sea level, thickness and cell size [world units], also used by the
// shaders through WeatherRenderData. The clouds are simulated in world space around the sea level
// (not around the player/camera) and drift with the wind
// The cloud blocks scale with the height (same look from the ground, the cells fade out at cell * 40..120)
// The height variance of the cells and the gap to the high deck are relative to the cell size (sky.fs)
// The tornado/waterspout funnels and lightning bolts reach up to the cloud base
#define WEATHER_CLOUD_HEIGHT 600.0f
#define WEATHER_CLOUD_BASE (WEATHER_SEA_LEVEL + WEATHER_CLOUD_HEIGHT)
// Thickness = max. height of a cloud, the clouds are made of voxels of WEATHER_CLOUD_CELL / 5 (sky.fs)
#define WEATHER_CLOUD_THICKNESS 168.0f
#define WEATHER_CLOUD_CELL 140.0f

// Ground fog (WEATHER_FOG): flat fog layer that fills the valleys around the camera (valley fog)
//      the layer starts at the valley floor (low ground of the area around the camera, found by weather_fog_floor)
//      thin core with full density at the valley floor, above it a long exponential falloff
//      (no visible top: the fog gets gradually thinner with the height, hills stick out of the dense part)
// Density of the core [1/world unit] at strength 1 (0.12 = ~70 % fog after 10 m, ~95 % after 25 m)
// Thickness of the core above the valley floor + height where the density above the core dropped to 1/e
// [world units], min. = strength 0, max. = strength 1 (strength 1: 50 % density ~30 m above the core, 10 % ~100 m)
#define WEATHER_GROUND_FOG_DENSITY 0.12f
#define WEATHER_GROUND_FOG_THICKNESS_MIN 2.0f
#define WEATHER_GROUND_FOG_THICKNESS_MAX 12.0f
#define WEATHER_GROUND_FOG_HEIGHT_MIN 12.0f
#define WEATHER_GROUND_FOG_HEIGHT_MAX 45.0f

// Valley floor sampling: grid of (2 * RADIUS + 1)^2 ground heights around the camera, every INTERVAL seconds
// The floor follows the samples with FLOOR_SPEED [1/s] (no jumps when the camera moves)
#define WEATHER_FOG_FLOOR_RADIUS 3
#define WEATHER_FOG_FLOOR_SPACING 60.0f
#define WEATHER_FOG_FLOOR_INTERVAL 0.5f
#define WEATHER_FOG_FLOOR_SPEED 0.5f

// Max. wind speed at strength 1 [world units/s]
#define WEATHER_WIND_SPEED_MAX 14.0f

// Speed of the clouds relative to the wind at the ground
// The wind is stronger at this height, the same speed as at the ground would hardly be visible from below
#define WEATHER_CLOUD_DRIFT 4.0

// Part of the direct light of the stars that is lost with a cloud coverage of 1
#define WEATHER_CLOUD_LIGHT_LOSS 0.75f

// Fade speed of the current values towards the settings [1/s]
#define WEATHER_FADE_SPEED 0.35f

// Max. particles per draw call at strength 1 (the instance count of the weather pass)
#define WEATHER_RAIN_PARTICLES 36000
#define WEATHER_SNOW_PARTICLES 24000
#define WEATHER_HAIL_PARTICLES 16000
#define WEATHER_TORNADO_PARTICLES 22000
#define WEATHER_WATERSPOUT_PARTICLES 9000

#define WEATHER_DUST_PARTICLES 7000
#define WEATHER_BOLT_SEGMENTS 48

// Settings of the simulation window
struct WeatherSettings {
    bool enabled[WEATHER_TYPE_SIZE];

    // 0..1, types without a slider use 1
    f32 strength[WEATHER_TYPE_SIZE];

    // Radians, 0 = +x
    f32 wind_direction;

    // 0 = white clouds, 0.5 = gray, 1 = as dark as in a storm
    f32 cloud_darkness;
};

// Moving phenomenon on the ground (tornado, waterspout)
struct WeatherFunnel {
    bool active;

    // Position of the base (world units), y = ground/water surface
    f32 x;
    f32 y;
    f32 z;

    // Movement direction (radians)
    f32 heading;

    // Waterspout: real time until the next search for open water [s]
    f32 search_timer;
};

struct Weather {
    WeatherSettings settings;

    // Current values (fading towards the settings)
    f32 current[WEATHER_TYPE_SIZE];
    f32 cloud_darkness;

    // Real time [s]
    f64 time;

    // Current wind (world units/s) incl. gusts
    f32 wind_x;
    f32 wind_z;
    f32 gust;

    // Cloud drift (world units)
    f64 cloud_offset_x;
    f64 cloud_offset_z;

    // Lightning
    f32 flash;
    f32 lightning_timer;
    f32 bolt_x;
    f32 bolt_y;
    f32 bolt_z;
    f32 bolt_seed;
    f32 bolt_time;

    WeatherFunnel tornado;
    WeatherFunnel waterspout;

    // Valley floor of the ground fog (world units) + time until the next sampling [s]
    f32 fog_floor;
    f32 fog_floor_target;
    f32 fog_floor_timer;
    bool fog_floor_valid;

    // Derived values, filled by weather_apply_to_sky()
    f32 fog_color[3];
    f32 haze;
    f32 fog_distance_factor;
    f32 light_level;

    uint32 rng;
};

// Side of a quadrant [world units]
#define WEATHER_QUADRANT_SIZE 10.0f

// Weather of one quadrant of the map
struct WeatherQuadrant {
    // Wind incl. gusts [world units/s]
    f32 wind_x;
    f32 wind_z;

    // Current strength of the effects (0..1), index = WeatherType
    f32 strength[WEATHER_TYPE_SIZE];

    // How likely an effect starts (0..1), index = WeatherType
    f32 probability[WEATHER_TYPE_SIZE];

    // How strong the wind waves of the liquid are (0..1), without wind there is only a small swell = 0
    f32 wave_strength;
};

/**
 * Weather data of a frame for the render thread (part of RenderFrame::data)
 * v[] is uploaded as "uniform vec4 weather[WEATHER_RENDER_VEC4]" to sky.fs + weather.vs
 *
 * WARNING: the layout must match the shaders
 *      0: rain, snow, hail (current strength), time [s] (wrapped)
 *      1: wind x, wind z [units/s], gust (0..1), cloud coverage (0..1)
 *      2: cloud offset x, z [units], cloud darkness (0..1), lightning flash (0..1)
 *      3: bolt x, ground y, z, bolt seed (< 0 = no bolt)
 *      4: tornado x, ground y, z, strength (0 = off)
 *      5: waterspout x, water y, z, strength (0 = off)
 *      6: fog/haze color (linear rgb), sky haze (0..1)
 *      7: cloud base, cloud thickness, cloud cell size [units], dust storm (0..1)
 *      8: light level (0..1, daylight + weather), viewport height [px] (set by the renderer),
 *         ground fog density at the sea level [1/units], ground fog falloff height [units]
 */
#define WEATHER_RENDER_VEC4 9

struct WeatherRenderData {
    f32 v[WEATHER_RENDER_VEC4][4];

    // Factor for the fog distance of the terrain (1 = clear, small = dense fog)
    f32 fog_distance_factor;

    // Distance where the fog is fully opaque [world units] = view distance of the settings * fog_distance_factor
    // Set by the scene (gpu_view_distance), the terrain beyond it isn't drawn
    f32 fog_distance;

    // Top of the ground fog layer [world units], calculated from WEATHER_GROUND_FOG_*
    f32 ground_fog_top;

    // Instance counts of the weather pass (0 = not drawn)
    int32 rain_count;
    int32 snow_count;
    int32 hail_count;
    int32 tornado_count;
    int32 waterspout_count;
    int32 dust_count;
    int32 bolt_segments;
};

/**
 * Returns a random value in [0, 1]
 *
 * @param Weather* weather Weather state (owns the RNG)
 *
 * @return f32
 */
static inline
f32 weather_random(Weather* const weather) NO_EXCEPT
{
    uint32 x = weather->rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    weather->rng = x;

    return (f32) (x & 0xFFFFFF) / (f32) 0x1000000;
}

/**
 * Moves a value towards a target by at most step
 *
 * @param f32   value   Current value
 * @param f32   target  Target value
 * @param f32   step    Maximum change
 *
 * @return f32
 */
FORCE_INLINE
f32 weather_approach(f32 value, f32 target, f32 step) NO_EXCEPT
{
    return value < target
        ? (value + step > target ? target : value + step)
        : (value - step < target ? target : value - step);
}

/**
 * Returns the terrain height (top of the terrain or water surface) in world units
 *
 * @param const VoxelWorldQuery* world    Terrain queries
 * @param f32                    x        World x
 * @param f32                    z        World z
 * @param bool*                  is_water Output flag if the position is open water (optional)
 *
 * @return f32
 */
static inline
f32 weather_ground_height(
    const VoxelWorldQuery* const world,
    f32 x, f32 z, bool* const is_water = NULL
) NO_EXCEPT
{
    const int32 height = voxel_world_column_height(
        world,
        floor_to_int32(x / VOXEL_WORLD_SIZE + 0.5f),
        floor_to_int32(z / VOXEL_WORLD_SIZE + 0.5f)
    );

    const int32 top = oms_max(height, (int32) VOXEL_WORLD_WATER_LEVEL);
    if (is_water) {
        // At least 2 voxels deep, otherwise it is just a puddle at the shore
        *is_water = height <= VOXEL_WORLD_WATER_LEVEL - 2;
    }

    // The voxel v covers [v - 0.5, v + 0.5] * VOXEL_WORLD_SIZE
    return ((f32) top + 0.5f) * VOXEL_WORLD_SIZE;
}

/**
 * Initializes the weather state
 *
 * @param Weather*  weather Weather state
 * @param uint32    seed    RNG seed (0 = default seed)
 *
 * @return void
 */
inline
void weather_init(Weather* const weather, uint32 seed) NO_EXCEPT
{
    ZERO_PTR(weather);
    weather->rng = seed ? seed : 0x9E3779B9;
    weather->bolt_seed = -1.0f;
    weather->fog_distance_factor = 1.0f;
    weather->light_level = 1.0f;

    for (int32 i = 0; i < WEATHER_TYPE_SIZE; ++i) {
        weather->settings.strength[i] = 1.0f;
    }
}

/**
 * Places a funnel in front of the camera
 *
 * @param Weather*               weather  Weather state
 * @param WeatherFunnel*         funnel   Funnel
 * @param const VoxelWorldQuery* world    Terrain queries
 * @param v3_f32                 camera   Camera position
 * @param v3_f32                 front    Camera direction
 * @param f32                    distance Distance in world units
 *
 * @return void
 */
static inline
void weather_funnel_spawn(
    Weather* const weather, WeatherFunnel* const funnel, const VoxelWorldQuery* const world,
    v3_f32 camera, v3_f32 front, f32 distance
) NO_EXCEPT
{
    f32 fx = front.x;
    f32 fz = front.z;
    const f32 len = sqrtf(fx * fx + fz * fz);
    if (len < 0.001f) {
        fx = 1.0f;
        fz = 0.0f;
    } else {
        fx /= len;
        fz /= len;
    }

    const f32 side = (weather_random(weather) - 0.5f) * distance * 0.6f;
    funnel->x = camera.x + fx * distance - fz * side;
    funnel->z = camera.z + fz * distance + fx * side;
    funnel->y = weather_ground_height(world, funnel->x, funnel->z);
    funnel->heading = weather_random(weather) * (f32) OMS_TWO_PI_F32;
    funnel->active = true;
}

/**
 * Searches open water around the camera for the waterspout
 * Samples rings around the camera, prefers water in front of the camera and close to it
 *
 * @param Weather*               weather Weather state
 * @param WeatherFunnel*         funnel  Funnel
 * @param const VoxelWorldQuery* world   Terrain queries
 * @param v3_f32                 camera  Camera position
 * @param v3_f32                 front   Camera direction
 *
 * @return bool false if there is no open water nearby
 */
static inline
bool weather_waterspout_find(
    Weather* const weather, WeatherFunnel* const funnel, const VoxelWorldQuery* const world,
    v3_f32 camera, v3_f32 front
) NO_EXCEPT
{
    bool found = false;
    f32 best = 1e30f;

    for (int32 ring = 1; ring <= 10; ++ring) {
        const f32 radius = 18.0f * (f32) ring;
        const int32 samples = 8 + ring * 4;

        for (int32 i = 0; i < samples; ++i) {
            const f32 angle = (f32) OMS_TWO_PI_F32 * ((f32) i + 0.5f) / (f32) samples;
            f32 dz;
            f32 dx;
            SINCOSF(angle, dz, dx);
            const f32 x = camera.x + dx * radius;
            const f32 z = camera.z + dz * radius;

            bool water;
            const f32 y = weather_ground_height(world, x, z, &water);
            if (!water) {
                continue;
            }

            // Behind the camera counts as further away
            const f32 facing = dx * front.x + dz * front.z;
            const f32 score = radius * (1.6f - 0.6f * facing);
            if (score < best) {
                best = score;
                funnel->x = x;
                funnel->y = y;
                funnel->z = z;
                found = true;
            }
        }
    }

    if (found) {
        funnel->heading = weather_random(weather) * (f32) OMS_TWO_PI_F32;
        funnel->active = true;
    }

    return found;
}

/**
 * Moves a funnel with the wind + a meandering heading
 * over_water = the funnel has to stay on open water (waterspout), it turns around at the shore
 *
 * @param Weather*               weather    Weather state
 * @param WeatherFunnel*         funnel     Funnel
 * @param const VoxelWorldQuery* world      Terrain queries
 * @param f32                    speed      Movement speed
 * @param f32                    dt         Time step [s]
 * @param bool                   over_water Keep the funnel on open water
 *
 * @return void
 */
static inline
void weather_funnel_move(
    Weather* const weather, WeatherFunnel* const funnel, const VoxelWorldQuery* const world,
    f32 speed, f32 dt, bool over_water
) NO_EXCEPT
{
    funnel->heading += (weather_random(weather) - 0.5f) * 1.5f * dt;

    f32 heading_s;
    f32 heading_c;
    SINCOSF(funnel->heading, heading_s, heading_c);

    const f32 vx = heading_c * speed + weather->wind_x * 0.25f;
    const f32 vz = heading_s * speed + weather->wind_z * 0.25f;
    const f32 x = funnel->x + vx * dt;
    const f32 z = funnel->z + vz * dt;

    bool water;
    const f32 y = weather_ground_height(world, x, z, &water);
    if (over_water && !water) {
        // Turn around at the shore
        funnel->heading += (f32) OMS_PI_F32 * (0.75f + 0.5f * weather_random(weather));

        return;
    }

    funnel->x = x;
    funnel->z = z;

    // The base follows the terrain smoothly
    funnel->y += (y - funnel->y) * (1.0f - expf(-dt * 4.0f));
}

/**
 * Returns the valley floor around the camera (base of the ground fog layer)
 *
 * Samples a grid of ground heights around the camera (the water surface counts as ground).
 * The floor is close to the lowest samples -> the fog fills the valleys, hills + mountains stick out.
 *
 * @param const VoxelWorldQuery* world  Terrain queries
 * @param v3_f32                 camera Camera position (world units)
 *
 * @return f32 Height (world units)
 */
static inline
f32 weather_fog_floor(const VoxelWorldQuery* const world, v3_f32 camera) NO_EXCEPT
{
    f32 lowest = 1.0e9f;
    f32 sum = 0.0f;
    int32 count = 0;

    for (int32 z = -WEATHER_FOG_FLOOR_RADIUS; z <= WEATHER_FOG_FLOOR_RADIUS; ++z) {
        for (int32 x = -WEATHER_FOG_FLOOR_RADIUS; x <= WEATHER_FOG_FLOOR_RADIUS; ++x) {
            const f32 h = weather_ground_height(
                world,
                camera.x + (f32) x * WEATHER_FOG_FLOOR_SPACING,
                camera.z + (f32) z * WEATHER_FOG_FLOOR_SPACING
            );

            lowest = oms_min(lowest, h);
            sum += h;
            ++count;
        }
    }

    // Mostly the lowest ground, a bit of the average (a single hole doesn't pull the whole layer down)
    return lowest + (sum / (f32) count - lowest) * 0.2f;
}

/**
 * Advances the weather
 *
 * @param Weather*               weather Weather state
 * @param const VoxelWorldQuery* world   Terrain queries
 * @param f64                    dt      Real time [s]
 * @param v3_f32                 camera  Camera position (world units)
 * @param v3_f32                 front   Camera direction
 *
 * @return void
 */
inline
void weather_update(
    Weather* const weather, const VoxelWorldQuery* const world,
    f64 dt, v3_f32 camera, v3_f32 front
) NO_EXCEPT
{
    const f32 step = (f32) dt;
    weather->time += dt;

    // Fade towards the settings
    for (int32 i = 0; i < WEATHER_TYPE_SIZE; ++i) {
        const f32 target = weather->settings.enabled[i] ? weather->settings.strength[i] : 0.0f;
        weather->current[i] = weather_approach(weather->current[i], target, WEATHER_FADE_SPEED * step);
    }

    weather->cloud_darkness = weather_approach(
        weather->cloud_darkness, weather->settings.cloud_darkness, WEATHER_FADE_SPEED * step
    );

    const f32* const c = weather->current;
    const f32 t = (f32) fmod(weather->time, 10000.0);

    // Wind: only the wind setting, the storm adds gusts to an existing wind (no wind -> no gusts)
    // The dust storm drifts on its own without wind
    const f32 gust_noise = 0.5f + 0.3f * sinf(t * 0.73f) + 0.2f * sinf(t * 2.31f + 1.3f);
    weather->gust = oms_clamp<f32>(c[WEATHER_STORM] * gust_noise, 0.0f, 1.0f);

    f32 speed = c[WEATHER_WIND] * WEATHER_WIND_SPEED_MAX;
    speed *= 1.0f + weather->gust * 0.8f;

    const f32 direction = weather->settings.wind_direction + 0.15f * sinf(t * 0.11f) * (0.3f + weather->gust);
    f32 direction_s;
    f32 direction_c;
    SINCOSF(direction, direction_s, direction_c);
    weather->wind_x = direction_c * speed;
    weather->wind_z = direction_s * speed;

    // Valley floor of the ground fog (only sampled while there is fog)
    if (c[WEATHER_FOG] > 0.0f) {
        weather->fog_floor_timer -= step;
        if (weather->fog_floor_timer <= 0.0f || !weather->fog_floor_valid) {
            weather->fog_floor_timer = WEATHER_FOG_FLOOR_INTERVAL;

            const f32 target = weather_fog_floor(world, camera);
            if (!weather->fog_floor_valid) {
                weather->fog_floor = target;
                weather->fog_floor_valid = true;
            }

            weather->fog_floor_target = target;
        }

        weather->fog_floor += (weather->fog_floor_target - weather->fog_floor) * oms_min(step * WEATHER_FOG_FLOOR_SPEED, 1.0f);
    } else {
        weather->fog_floor_valid = false;
    }

    // The clouds drift with the wind
    weather->cloud_offset_x += (f64) weather->wind_x * dt * WEATHER_CLOUD_DRIFT;
    weather->cloud_offset_z += (f64) weather->wind_z * dt * WEATHER_CLOUD_DRIFT;

    // Lightning (storm): random strikes around the camera, a strike flashes twice
    weather->flash = oms_max(0.0f, weather->flash - step * 2.5f);
    weather->bolt_time += step;
    if (c[WEATHER_STORM] > 0.2f) {
        weather->lightning_timer -= step;
        if (weather->lightning_timer <= 0.0f) {
            const f32 angle = weather_random(weather) * (f32) OMS_TWO_PI_F32;
            const f32 distance = 80.0f + weather_random(weather) * 900.0f;

            f32 angle_s;
            f32 angle_c;
            SINCOSF(angle, angle_s, angle_c);
            weather->bolt_x = camera.x + angle_c * distance;
            weather->bolt_z = camera.z + angle_s * distance;
            weather->bolt_y = weather_ground_height(world, weather->bolt_x, weather->bolt_z);
            weather->bolt_seed = weather_random(weather) * 1000.0f;
            weather->bolt_time = 0.0f;
            weather->flash = 1.0f;

            weather->lightning_timer = (1.5f + weather_random(weather) * 7.0f) / c[WEATHER_STORM];
        }
    }

    // Second flash of the same strike
    if (weather->bolt_time > 0.12f && weather->bolt_time < 0.12f + step) {
        weather->flash = oms_max(weather->flash, 0.7f);
    }

    if (weather->bolt_time > 0.45f) {
        weather->bolt_seed = -1.0f;
    }

    // Tornado: appears in front of the camera, moves over the terrain, respawns if it is too far away
    WeatherFunnel* const tornado = &weather->tornado;
    if (c[WEATHER_TORNADO] > 0.0f) {
        const f32 dx = tornado->x - camera.x;
        const f32 dz = tornado->z - camera.z;
        if (!tornado->active || dx * dx + dz * dz > 220.0f * 220.0f) {
            weather_funnel_spawn(weather, tornado, world, camera, front, 70.0f);
        }

        weather_funnel_move(weather, tornado, world, 2.5f, step, false);
    } else {
        tornado->active = false;
    }

    // Waterspout: only on open water, searches the water around the camera
    WeatherFunnel* const spout = &weather->waterspout;
    if (c[WEATHER_WATERSPOUT] > 0.0f) {
        const f32 dx = spout->x - camera.x;
        const f32 dz = spout->z - camera.z;
        if (spout->active && dx * dx + dz * dz > 240.0f * 240.0f) {
            spout->active = false;
        }

        if (!spout->active) {
            spout->search_timer -= step;
            if (spout->search_timer <= 0.0f) {
                spout->search_timer = 2.0f;
                weather_waterspout_find(weather, spout, world, camera, front);
            }
        } else {
            weather_funnel_move(weather, spout, world, 1.5f, step, true);
        }
    } else {
        spout->active = false;
        spout->search_timer = 0.0f;
    }
}

/**
 * Returns the cloud coverage (0..1)
 *
 * Only the cloud setting, rain/storm etc. don't create clouds.
 *
 * @param const Weather* weather Weather state
 *
 * @return f32
 */
FORCE_INLINE
f32 weather_cloud_coverage(const Weather* const weather) NO_EXCEPT
{
    return weather->current[WEATHER_CLOUDS];
}

/**
 * Returns the cloud darkness (0..1)
 *
 * 0 = white, 0.5 = gray, 1 = storm. The storm darkens existing clouds (only visible with clouds).
 *
 * @param const Weather* weather Weather state
 *
 * @return f32
 */
FORCE_INLINE
f32 weather_cloud_darkness(const Weather* const weather) NO_EXCEPT
{
    return oms_clamp<f32>(oms_max(weather->cloud_darkness, weather->current[WEATHER_STORM] * 0.85f), 0.0f, 1.0f);
}

/**
 * Applies the weather to the sky/light data of the terrain (after solar_system_sky())
 *      less direct sunlight (clouds, fog, dust), more diffuse light under clouds, lightning flash
 *      fog distance + haze (only fog + the dust of the dust storm, rain/snow/hail/storm don't reduce the visibility)
 *      fog color (also tinted by the precipitation)
 * Also fills the derived values of the weather (fog color, haze, light level)
 *
 * @param Weather*      weather Weather state
 * @param SolarSkyData* sky     Sky data to modify
 *
 * @return void
 */
inline
void weather_apply_to_sky(Weather* const weather, SolarSkyData* const sky) NO_EXCEPT
{
    const f32* const c = weather->current;
    const f32 coverage = weather_cloud_coverage(weather);
    const f32 darkness = weather_cloud_darkness(weather);
    const f32 daylight = sky->valid ? sky->daylight : 1.0f;

    // Visibility (fog distance + haze), only fog and the dust of the dust storm
    // Rain, snow and hail don't change the fog/render distance, they are only the particles of the weather pass
    const f32 factor = (1.0f - 0.7f * c[WEATHER_FOG])
        * (1.0f - 0.85f * c[WEATHER_DUST_STORM]);
    weather->fog_distance_factor = oms_max(factor, 0.035f);
    weather->haze = oms_clamp<f32>(1.0f - weather->fog_distance_factor, 0.0f, 1.0f);

    // Fog color (display colors, weighted by fog, dust, rain/hail + snow), darker at night
    // Precipitation only tints the color, the haze (= fog visible at all) comes from fog + dust
    const f32 w_gray = c[WEATHER_FOG] + 0.001f;
    const f32 w_dust = c[WEATHER_DUST_STORM] * 1.5f;
    const f32 w_rain = c[WEATHER_RAIN] * 0.6f + c[WEATHER_HAIL] * 0.5f;
    const f32 w_snow = c[WEATHER_SNOW] * 0.75f;
    const f32 w_sum = w_gray + w_dust + w_rain + w_snow;

    const f32 gray = 0.62f;
    f32 color[3] = {
        (gray * w_gray + 0.62f * w_dust + 0.52f * w_rain + 0.82f * w_snow) / w_sum,
        (gray * w_gray + 0.47f * w_dust + 0.56f * w_rain + 0.84f * w_snow) / w_sum,
        (gray * 1.05f * w_gray + 0.30f * w_dust + 0.62f * w_rain + 0.88f * w_snow) / w_sum,
    };

    const f32 light = (0.06f + 0.94f * daylight) * (1.0f - 0.45f * coverage * (0.4f + 0.6f * darkness));
    weather->light_level = oms_clamp<f32>(light + weather->flash * 0.8f, 0.0f, 1.0f);

    for (int32 i = 0; i < 3; ++i) {
        weather->fog_color[i] = srgb_to_linear(oms_clamp<f32>(color[i] * weather->light_level, 0.0f, 1.0f));
    }

    // Light of the terrain (lights)
    //      0: star A direction
    //      1: star A radiance
    //      2: star B direction
    //      3: star B radiance
    //      4: ambient
    //      5: fog color
    const f32 direct = (1.0f - WEATHER_CLOUD_LIGHT_LOSS * coverage) * (1.0f - 0.5f * c[WEATHER_FOG]) * (1.0f - 0.6f * c[WEATHER_DUST_STORM]);

    // Display colors of the cloud light + lightning (srgb_to_linear_constant(): converted at compile time)
    CONSTEXPR f32 cloud_light = srgb_to_linear_constant(0.3f);
    CONSTEXPR f32 flash_light = srgb_to_linear_constant(0.75f);

    for (int32 i = 0; i < 3; ++i) {
        sky->lights[1][i] *= direct;
        sky->lights[3][i] *= direct;

        // Diffuse light under the clouds + lightning
        sky->lights[4][i] += cloud_light * coverage * daylight * (1.0f - 0.7f * darkness)
            + flash_light * weather->flash * (i == 2 ? 1.0f : 0.9f);

        sky->lights[5][i] += (weather->fog_color[i] - sky->lights[5][i]) * weather->haze;
    }
}

/**
 * Fills the weather data of a frame for the render thread
 *
 * @param const Weather*        weather Weather state
 * @param WeatherRenderData*    out     Render data
 *
 * @return void
 */
inline
void weather_render_data(const Weather* const weather, WeatherRenderData* const out) NO_EXCEPT
{
    ZERO_PTR(out);

    const f32* const c = weather->current;

    // Wrapped for the shader precision, the particles jump once per wrap
    const f32 t = (f32) fmod(weather->time, 3600.0);

    out->v[0][0] = c[WEATHER_RAIN];
    out->v[0][1] = c[WEATHER_SNOW];
    out->v[0][2] = c[WEATHER_HAIL];
    out->v[0][3] = t;

    out->v[1][0] = weather->wind_x;
    out->v[1][1] = weather->wind_z;
    out->v[1][2] = weather->gust;
    out->v[1][3] = weather_cloud_coverage(weather);

    // Wrapped in multiples of the cloud cells (the pattern repeats -> no jump)
    const f64 wrap = (f64) WEATHER_CLOUD_CELL * 4096.0;
    out->v[2][0] = (f32) fmod(weather->cloud_offset_x, wrap);
    out->v[2][1] = (f32) fmod(weather->cloud_offset_z, wrap);
    out->v[2][2] = weather_cloud_darkness(weather);
    out->v[2][3] = weather->flash;

    out->v[3][0] = weather->bolt_x;
    out->v[3][1] = weather->bolt_y;
    out->v[3][2] = weather->bolt_z;
    out->v[3][3] = weather->bolt_seed;

    if (weather->tornado.active) {
        out->v[4][0] = weather->tornado.x;
        out->v[4][1] = weather->tornado.y;
        out->v[4][2] = weather->tornado.z;
        out->v[4][3] = c[WEATHER_TORNADO];
    }

    if (weather->waterspout.active) {
        out->v[5][0] = weather->waterspout.x;
        out->v[5][1] = weather->waterspout.y;
        out->v[5][2] = weather->waterspout.z;
        out->v[5][3] = c[WEATHER_WATERSPOUT];
    }

    out->v[6][0] = weather->fog_color[0];
    out->v[6][1] = weather->fog_color[1];
    out->v[6][2] = weather->fog_color[2];
    out->v[6][3] = weather->haze;

    out->v[7][0] = WEATHER_CLOUD_BASE;
    out->v[7][1] = WEATHER_CLOUD_THICKNESS;
    out->v[7][2] = WEATHER_CLOUD_CELL;
    out->v[7][3] = c[WEATHER_DUST_STORM];

    out->v[8][0] = weather->light_level;

    // Ground fog: denser + higher with the fog strength (only the fog, no other type)
    out->v[8][2] = c[WEATHER_FOG] * WEATHER_GROUND_FOG_DENSITY;
    out->v[8][3] = WEATHER_GROUND_FOG_HEIGHT_MIN + (WEATHER_GROUND_FOG_HEIGHT_MAX - WEATHER_GROUND_FOG_HEIGHT_MIN) * c[WEATHER_FOG];
    out->ground_fog_top = (weather->fog_floor_valid ? weather->fog_floor : WEATHER_SEA_LEVEL)
        + WEATHER_GROUND_FOG_THICKNESS_MIN + (WEATHER_GROUND_FOG_THICKNESS_MAX - WEATHER_GROUND_FOG_THICKNESS_MIN) * c[WEATHER_FOG];

    out->fog_distance_factor = weather->fog_distance_factor;

    out->rain_count = (int32) (c[WEATHER_RAIN] * WEATHER_RAIN_PARTICLES);
    out->snow_count = (int32) (c[WEATHER_SNOW] * WEATHER_SNOW_PARTICLES);
    out->hail_count = (int32) (c[WEATHER_HAIL] * WEATHER_HAIL_PARTICLES);
    out->tornado_count = weather->tornado.active ? WEATHER_TORNADO_PARTICLES : 0;
    out->waterspout_count = weather->waterspout.active ? WEATHER_WATERSPOUT_PARTICLES : 0;
    out->dust_count = (int32) (c[WEATHER_DUST_STORM] * WEATHER_DUST_PARTICLES);
    out->bolt_segments = weather->bolt_seed >= 0.0f ? WEATHER_BOLT_SEGMENTS : 0;
}


/**
 * Weather of a quadrant
 *
 * The weather is the same everywhere except of the tornado + waterspout, they are only in the quadrant of their base.
 * It is only changed by the settings, nothing starts on its own -> all probabilities are 0.
 *
 * @param const Weather*    weather     Weather state
 * @param f32               x           Min. corner of the quadrant [world units]
 * @param f32               z           Min. corner of the quadrant [world units]
 * @param int32             liquid      VoxelLiquidKind of the quadrant
 * @param WeatherQuadrant*  out         Output
 *
 * @return void
 */
inline
void weather_quadrant(
    const Weather* const __restrict weather, f32 x, f32 z, int32 liquid, WeatherQuadrant* const __restrict out
) NO_EXCEPT
{
    ZERO_PTR(out);
    out->wind_x = weather->wind_x;
    out->wind_z = weather->wind_z;
    memcpy(out->strength, weather->current, sizeof(out->strength));

    const WeatherFunnel* const funnels[] = { &weather->tornado, &weather->waterspout };
    const WeatherType types[] = { WEATHER_TORNADO, WEATHER_WATERSPOUT };
    for (int32 i = 0; i < (int32) ARRAY_COUNT(funnels); ++i) {
        const WeatherFunnel* const funnel = funnels[i];
        if (!funnel->active
            || funnel->x < x || funnel->x >= x + WEATHER_QUADRANT_SIZE
            || funnel->z < z || funnel->z >= z + WEATHER_QUADRANT_SIZE
        ) {
            out->strength[types[i]] = 0.0f;
        }
    }

    const f32 speed = sqrtf(out->wind_x * out->wind_x + out->wind_z * out->wind_z);
    out->wave_strength = VOXEL_LIQUID_WAVES[liquid] * oms_min(speed / WEATHER_WIND_SPEED_MAX, 1.0f);
}

#endif
