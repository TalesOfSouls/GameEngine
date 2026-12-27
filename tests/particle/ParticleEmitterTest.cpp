#include "../TestFramework.h"
#include "../../particle/ParticleEmitter.h"
#include "../../particle/ParticleEffect.h"

/**
 * Tests for the particle emitters: generated particles, their lights + order
 */

static Particle particle_test_particles[2][PARTICLE_EMITTER_PARTICLES_MAX];

static ParticleEmitter particle_test_emitter(int32 kind) {
    ParticleEmitter emitter = {};
    emitter.position[0] = 12.0f;
    emitter.position[1] = 3.0f;
    emitter.position[2] = -7.0f;
    emitter.rotation[3] = 1.0f;
    emitter.scale = 1.0f;
    emitter.seed = 77;
    emitter.state = PARTICLE_DEFAULTS[kind];

    return emitter;
}

static void test_particle_emitter_particles() {
    for (int32 kind = 0; kind < PARTICLE_COUNT; ++kind) {
        ParticleEmitter emitter = particle_test_emitter(kind);
        const f32 camera[3] = { emitter.position[0], emitter.position[1], emitter.position[2] };

        // Strange settings must also stay inside of the culling radius
        for (int32 variant = 0; variant < 5; ++variant) {
            if (variant == 1) {
                emitter.state.weather_wind = 0;
                emitter.state.wind = 3.0f;
                emitter.state.wind_direction = 77.0f;
                emitter.state.variation = 1.0f;
                emitter.state.turbulence = 2.0f;
                emitter.scale = 2.5f;
            } else if (variant == 2) {
                emitter.state.burst = 2.0f;
                emitter.state.rate = 2000.0f;
                emitter.state.life = 20.0f;
            } else if (variant == 3) {
                emitter.state.area = PARTICLE_AREA_BOX;
                emitter.state.width = 60.0f;
                emitter.state.depth = 5.0f;
                emitter.state.area_height = 7.0f;
            } else if (variant == 4) {
                emitter.state.limit_height = 2.0f;
                emitter.state.limit_width = 30.0f;

                // The area of a spell isn't moved into the box
                emitter.state.area_height = (PARTICLE_SPELL_BITS >> kind) & 1U ? 0.0f : emitter.state.area_height;
            }

            const f32 radius = particle_emitter_radius(&emitter);

            int32 total = 0;
            for (int32 frame = 0; frame < 5; ++frame) {
                const f64 time = 100000.0 + (f64) frame * 0.37;
                const int32 count = particle_emitter_particles(
                    &emitter, camera, time, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
                );
                total += count;

                bool is_valid = true;
                for (int32 i = 0; i < count; ++i) {
                    const Particle* const particle = &particle_test_particles[0][i];
                    const f32 x = particle->position[0] - emitter.position[0];
                    const f32 y = particle->position[1] - emitter.position[1];
                    const f32 z = particle->position[2] - emitter.position[2];

                    is_valid &= x * x + y * y + z * z <= radius * radius
                        && particle->position[3] >= 0.0f
                        && particle->color[3] >= 0.0f && particle->color[3] <= 1.0f;
                }
                TEST_TRUE(is_valid);

                // The same time always creates the same particles
                const int32 again = particle_emitter_particles(
                    &emitter, camera, time, particle_test_particles[1], PARTICLE_EMITTER_PARTICLES_MAX
                );
                TEST_EQUALS(again, count);
                TEST_TRUE(memcmp(particle_test_particles[0], particle_test_particles[1], sizeof(Particle) * count) == 0);
            }
            // The sky is above the box
            TEST_TRUE(total > 0 || (variant == 4 && ((PARTICLE_SKY_BITS >> kind) & 1U)));

            // Never more particles than allowed
            TEST_TRUE(particle_emitter_particles(&emitter, camera, 100000.0, particle_test_particles[0], 3) <= 3);
        }

        // Out of range
        const f32 far_camera[3] = { camera[0] + emitter.state.range + particle_area_radius(&emitter.state) * emitter.scale + 1.0f, camera[1], camera[2] };
        TEST_EQUALS(particle_emitter_particles(&emitter, far_camera, 100000.0, particle_test_particles[0], 100), 0);
    }
}

// Hail reaches the ground, bounces + never goes below it, the storm moves into the direction of the wind
static void test_particle_emitter_hail_storm() {
    ParticleEmitter emitter = particle_test_emitter(PARTICLE_HAIL);
    int32 count = particle_emitter_particles(
        &emitter, emitter.position, 1000.0, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
    );
    TEST_TRUE(count > 100);

    int32 bounces = 0;
    bool is_valid = true;
    for (int32 i = 0; i < count; ++i) {
        const Particle* const particle = &particle_test_particles[0][i];
        const f32 y = particle->position[1] - emitter.position[1];
        is_valid &= y >= -0.001f && y <= emitter.state.height + 0.001f;

        // The streak shows the direction of the movement
        bounces += particle->params[2] > 0.0f;
        is_valid &= particle->params[2] <= 0.0f || y < 0.5f;
    }
    TEST_TRUE(is_valid);
    TEST_TRUE(bounces > 0);

    // 90 degrees = +x
    emitter = particle_test_emitter(PARTICLE_SANDSTORM);
    emitter.state.wind_direction = 90.0f;
    count = particle_emitter_particles(
        &emitter, emitter.position, 1000.0, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
    );

    int32 clouds = 0;
    is_valid = true;
    for (int32 i = 0; i < count; ++i) {
        const Particle* const particle = &particle_test_particles[0][i];
        const bool is_cloud = !((uint32) particle->params[1] & PARTICLE_FLAG_STREAK);
        clouds += is_cloud;
        is_valid &= is_cloud || (particle->params[0] > 0.0f && fabsf(particle->params[3]) < 0.01f);
        is_valid &= particle->position[1] >= emitter.position[1] - 0.001f;
    }
    TEST_TRUE(is_valid);
    TEST_TRUE(clouds > count / 20 && clouds < count / 3);
}

// Fog needs its height above the ground, a tilted emitter has no ground
static void test_particle_emitter_fog() {
    ParticleEmitter emitter = particle_test_emitter(PARTICLE_FOG);
    const f32 camera[3] = { emitter.position[0] + 20.0f, emitter.position[1], emitter.position[2] };

    for (int32 tilted = 0; tilted < 2; ++tilted) {
        // 180 degrees around x
        emitter.rotation[0] = (f32) tilted;
        emitter.rotation[3] = (f32) !tilted;
        const int32 count = particle_emitter_particles(
            &emitter, camera, 1000.0, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
        );
        TEST_TRUE(count > 30);

        bool is_valid = true;
        for (int32 i = 0; i < count; ++i) {
            const Particle* const particle = &particle_test_particles[0][i];
            const f32 height = tilted ? PARTICLE_EMITTER_FOG_NO_GROUND : particle->position[1] - emitter.position[1];
            is_valid &= ((uint32) particle->params[1] & PARTICLE_FLAG_FOG) != 0;
            is_valid &= particle->params[2] == height && height >= 0.0f;
            is_valid &= particle->color[3] >= 0.0f && particle->color[3] <= emitter.state.opacity;
        }
        TEST_TRUE(is_valid);
    }
}

static f32 particle_test_center_x(const ParticleEmitter* emitter, f64 time, const WindHistory* wind) {
    const int32 count = particle_emitter_particles(
        emitter, emitter->position, time, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX, NULL, wind
    );

    f32 sum = 0.0f;
    for (int32 i = 0; i < count; ++i) {
        sum += particle_test_particles[0][i].position[0] - emitter->position[0];
    }

    return count ? sum / (f32) count : 0.0f;
}

// The weather moves the particles, a gust doesn't move the ones that are already flying at once
static void test_particle_emitter_weather() {
    static WindHistory wind;
    static WindHistory gust;
    const f64 frame = 1.0 / 60.0;
    f64 time = 1000.0;

    // Constant wind: the same result as the own wind (90 degrees = +x)
    memset(&wind, 0, sizeof(wind));
    for (int32 i = 0; i < 600; ++i, time += frame) {
        wind_history_update(&wind, time, 4.0f, 0.0f);
    }
    time -= frame;
    TEST_EQUALS_WITH_DELTA(wind.speed_max, 4.0f, 0.0001f);

    for (int32 kind = 0; kind < PARTICLE_COUNT; ++kind) {
        ParticleEmitter emitter = particle_test_emitter(kind);
        emitter.scale = 2.0f;
        emitter.state.rate = 200.0f;
        emitter.state.per_area = 0;
        if ((PARTICLE_CAST_BITS >> kind) & 1U) {
            emitter.state.life = 4.0f;
            emitter.state.burst = 4.0f;
        }
        emitter.state.weather_wind = 1;
        emitter.state.wind_influence = 0.5f;
        const int32 count = particle_emitter_particles(
            &emitter, emitter.position, time, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX, NULL, &wind
        );

        // The own wind is scaled with the object, the speed of the sand only matters for the own wind
        emitter.state.weather_wind = 0;
        emitter.state.wind = 1.0f;
        emitter.state.speed = kind == PARTICLE_SANDSTORM ? 1.0f : emitter.state.speed;
        emitter.state.wind_direction = 90.0f;
        const int32 expected = particle_emitter_particles(
            &emitter, emitter.position, time, particle_test_particles[1], PARTICLE_EMITTER_PARTICLES_MAX, NULL, &wind
        );
        TEST_TRUE(count > 0);
        TEST_EQUALS(count, expected);

        f32 difference = 0.0f;
        for (int32 i = 0; i < count; ++i) {
            for (int32 axis = 0; axis < 3; ++axis) {
                difference = oms_max(difference, fabsf(
                    particle_test_particles[0][i].position[axis] - particle_test_particles[1][i].position[axis]
                ));
            }
        }
        TEST_TRUE(difference < 0.01f);
    }

    // The own wind overwrites the weather
    ParticleEmitter smoke = particle_test_emitter(PARTICLE_SMOKE);
    smoke.state.wind_influence = 1.0f;
    TEST_TRUE(particle_test_center_x(&smoke, time, &wind) > 3.0f);
    smoke.state.weather_wind = 0;
    smoke.state.wind = 2.0f;
    smoke.state.wind_direction = 270.0f;
    TEST_TRUE(particle_test_center_x(&smoke, time, &wind) < -1.0f);

    // Sudden change from calm to a storm, every frame moves a particle only by the wind of this frame
    for (int32 kind = 0; kind < PARTICLE_COUNT; ++kind) {
        ParticleEmitter emitter = particle_test_emitter(kind);
        emitter.state.weather_wind = 1;
        emitter.state.wind_influence = 1.0f;

        // The time is in the middle of a cast
        if ((PARTICLE_CAST_BITS >> kind) & 1U) {
            emitter.state.life = 4.0f;
            emitter.state.burst = 4.0f;
        }

        // The default lightning is dark most of the time
        if (kind == PARTICLE_LIGHTNING) {
            emitter.state.rate = 20.0f;
        }

        memset(&gust, 0, sizeof(gust));
        time = 1000.0;
        for (int32 i = 0; i < 100; ++i, time += frame) {
            wind_history_update(&gust, time, 0.0f, 0.0f);
        }

        int32 before = particle_emitter_particles(
            &emitter, emitter.position, time, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX, NULL, &gust
        );
        TEST_TRUE(before > 0);

        // No time has passed since the last calm frame -> the particles are still at the same positions
        bool is_valid = true;
        wind_history_update(&gust, time, 20.0f, 0.0f);
        wind_history_update(&gust, time + 0.0001, 20.0f, 0.0f);
        const int32 after = particle_emitter_particles(
            &emitter, emitter.position, time, particle_test_particles[1], PARTICLE_EMITTER_PARTICLES_MAX, NULL, &gust
        );
        TEST_EQUALS(after, before);
        for (int32 i = 0; i < before; ++i) {
            // One frame with 20 m/s
            is_valid &= fabsf(particle_test_particles[0][i].position[0] - particle_test_particles[1][i].position[0]) < 0.5f;
        }
        TEST_TRUE(is_valid);

        // The wind turns: all particles stay in the culling radius
        for (int32 i = 1; i < 400; ++i) {
            wind_history_update(&gust, time + (f64) i * frame, i < 200 ? 20.0f : -20.0f, i < 300 ? 5.0f : -5.0f);
            if (i % 40) {
                continue;
            }

            const f32 radius = particle_emitter_radius(&emitter, &gust);
            before = particle_emitter_particles(
                &emitter, emitter.position, time + (f64) i * frame, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX, NULL, &gust
            );
            for (int32 k = 0; k < before; ++k) {
                f32 distance2 = 0.0f;
                for (int32 axis = 0; axis < 3; ++axis) {
                    const f32 d = particle_test_particles[0][k].position[axis] - emitter.position[axis];
                    distance2 += d * d;
                }
                is_valid &= distance2 <= radius * radius;
            }
        }
        TEST_TRUE(is_valid);
    }
}

// The particles start everywhere in the box, not only near the emitter
static void test_particle_emitter_box() {
    const int32 kinds[] = { PARTICLE_FIRE, PARTICLE_SPARKS, PARTICLE_FIREFLIES, PARTICLE_ORBS };
    for (int32 n = 0; n < (int32) ARRAY_COUNT(kinds); ++n) {
        ParticleEmitter emitter = particle_test_emitter(kinds[n]);
        emitter.state.area = PARTICLE_AREA_BOX;
        emitter.state.width = 20.0f;
        emitter.state.depth = 6.0f;
        emitter.state.height = 4.0f;
        emitter.state.area_height = 4.0f;
        emitter.state.rate = 2000.0f;

        // Only the start positions
        emitter.state.speed = 0.0f;
        emitter.state.gravity = 0.0f;
        emitter.state.turbulence = 0.0f;
        emitter.state.wind = 0.0f;
        emitter.state.life = 1.0f;

        const int32 count = particle_emitter_particles(
            &emitter, emitter.position, 100000.0, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
        );
        TEST_TRUE(count > 1000);

        f32 lo[3] = { 100.0f, 100.0f, 100.0f };
        f32 hi[3] = { -100.0f, -100.0f, -100.0f };
        int32 left = 0;
        for (int32 i = 0; i < count; ++i) {
            for (int32 axis = 0; axis < 3; ++axis) {
                const f32 v = particle_test_particles[0][i].position[axis] - emitter.position[axis];
                lo[axis] = oms_min(lo[axis], v);
                hi[axis] = oms_max(hi[axis], v);
            }
            left += particle_test_particles[0][i].position[0] < emitter.position[0];
        }

        TEST_TRUE(lo[0] >= -10.01f && lo[0] < -9.0f && hi[0] <= 10.01f && hi[0] > 9.0f);
        TEST_TRUE(lo[1] >= -0.01f && lo[1] < 0.5f && hi[1] <= 4.01f && hi[1] > 3.5f);
        TEST_TRUE(lo[2] >= -3.01f && lo[2] < -2.4f && hi[2] <= 3.01f && hi[2] > 2.4f);
        TEST_TRUE(left > count * 2 / 5 && left < count * 3 / 5);
    }
}

// A larger area has the same density + no holes, but never more particles than allowed
static void test_particle_emitter_per_area() {
    ParticleEmitter emitter = particle_test_emitter(PARTICLE_GROUND_FIRE);
    emitter.state.width = 5.0f;
    emitter.state.depth = 5.0f;

    // The whole area is near the camera
    const int32 small_count = particle_emitter_particles(
        &emitter, emitter.position, 1000.0, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
    );
    emitter.state.width = 10.0f;
    const int32 large_count = particle_emitter_particles(
        &emitter, emitter.position, 1000.0, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
    );
    TEST_TRUE(small_count > 200);
    TEST_TRUE(large_count > small_count * 17 / 10 && large_count < small_count * 23 / 10);

    // Low flames cover less, there have to be more of them
    emitter.state.limit_height = 0.5f;
    TEST_TRUE(particle_emitter_particles(
        &emitter, emitter.position, 1000.0, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
    ) > large_count * 2);
    emitter.state.limit_height = 0.0f;

    // Every square meter of a large fire has flames
    emitter.state.width = 40.0f;
    emitter.state.depth = 40.0f;
    emitter.state.turbulence = 0.0f;
    const int32 count = particle_emitter_particles(
        &emitter, emitter.position, 1000.0, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
    );
    TEST_TRUE(count < PARTICLE_EMITTER_PARTICLES_MAX);

    byte cells[20 * 20] = {};
    for (int32 i = 0; i < count; ++i) {
        const int32 x = (int32) ((particle_test_particles[0][i].position[0] - emitter.position[0] + 20.0f) * 0.5f);
        const int32 z = (int32) ((particle_test_particles[0][i].position[2] - emitter.position[2] + 20.0f) * 0.5f);
        cells[oms_clamp(z, 0, 19) * 20 + oms_clamp(x, 0, 19)] = 1;
    }

    int32 covered = 0;
    for (int32 i = 0; i < (int32) ARRAY_COUNT(cells); ++i) {
        covered += cells[i];
    }
    TEST_EQUALS(covered, (int32) ARRAY_COUNT(cells));

    // The particles outside of the view are skipped, the visible ones stay the same
    const ViewCone cone = { { emitter.position[0], emitter.position[1], emitter.position[2] }, { 1.0f, 0.0f, 0.0f }, 0.7071f, 0.7071f };
    const int32 visible = particle_emitter_particles(
        &emitter, emitter.position, 1000.0, particle_test_particles[1], PARTICLE_EMITTER_PARTICLES_MAX, &cone
    );
    TEST_TRUE(visible > 0 && visible < count * 2 / 3);

    int32 expected = 0;
    int32 found = 0;
    for (int32 i = 0; i < count; ++i) {
        const Particle* const particle = &particle_test_particles[0][i];
        const v3_f32 center = { particle->position[0], particle->position[1], particle->position[2] };
        if (!view_cone_sphere_is_visible(&cone, center, particle->position[3] * (1.0f + PARTICLE_EMITTER_FLAME_STRETCH))) {
            continue;
        }

        // Both lists have the same order
        ++expected;
        while (found < visible && memcmp(&particle_test_particles[1][found], particle, sizeof(Particle)) != 0) {
            ++found;
        }
    }
    TEST_TRUE(expected > 0 && found < visible);

    // The largest possible amount
    emitter.state.width = 80.0f;
    emitter.state.depth = 80.0f;
    emitter.state.rate = 2000.0f;
    TEST_TRUE(particle_emitter_particles(
        &emitter, emitter.position, 1000.0, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
    ) <= PARTICLE_EMITTER_PARTICLES_MAX);
}

// All particles stay in the limit box, no matter how large the area + the speed are
static void test_particle_emitter_limit() {
    for (int32 kind = 0; kind < PARTICLE_COUNT; ++kind) {
        ParticleEmitter emitter = particle_test_emitter(kind);
        emitter.state.area = PARTICLE_AREA_BOX;
        emitter.state.width = 20.0f;
        emitter.state.depth = 20.0f;
        emitter.state.area_height = 3.0f;
        emitter.state.rate = 2000.0f;
        emitter.state.per_area = 0;
        emitter.state.speed = 5.0f;
        emitter.state.limit_width = 12.0f;
        emitter.state.limit_depth = 6.0f;
        emitter.state.limit_height = 0.8f;

        // The area of a spell isn't moved into the box + a cast has no pause
        if ((PARTICLE_SPELL_BITS >> kind) & 1U) {
            emitter.state.area_height = 0.0f;
            emitter.state.height = 0.6f;
            emitter.state.burst = emitter.state.life;
        }

        const int32 count = particle_emitter_particles(
            &emitter, emitter.position, 1000.0, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
        );
        // Some spells only exist above the box
        TEST_TRUE(count > 0 || ((PARTICLE_SPELL_BITS >> kind) & 1U));

        bool is_valid = true;
        f32 top = 0.0f;
        for (int32 i = 0; i < count; ++i) {
            const Particle* const particle = &particle_test_particles[0][i];
            const f32 y = particle->position[1] - emitter.position[1];
            is_valid &= fabsf(particle->position[0] - emitter.position[0]) <= 6.001f
                && fabsf(particle->position[2] - emitter.position[2]) <= 3.001f
                && y <= 0.801f;

            // Flames are not cut off, their whole height fits into the box
            if ((PARTICLE_RISING_BITS >> kind) & 1U) {
                const f32 half = (uint32) particle->params[1] & PARTICLE_FLAG_PLANE
                    ? 0.0f
                    : (kind == PARTICLE_GROUND_FIRE ? particle->params[2] : particle->position[3]);
                is_valid &= y + half <= 0.801f;
            }
            top = oms_max(top, y);
        }
        TEST_TRUE(is_valid);
        TEST_TRUE(top > 0.3f || ((PARTICLE_SPELL_BITS >> kind) & 1U));
    }
}

static void test_particle_emitter_lights() {
    const f32 camera[3] = { 12.0f, 3.0f, -7.0f };
    EmitterLight lights[PARTICLE_EMITTER_LIGHTS_MAX];

    // Only the glowing kinds illuminate by default
    for (int32 kind = 0; kind < PARTICLE_COUNT; ++kind) {
        const ParticleEmitter emitter = particle_test_emitter(kind);

        int32 count_max = 0;
        for (int32 i = 0; i < 200; ++i) {
            const int32 count = particle_emitter_lights(&emitter, camera, 5.0 + 0.1 * (f64) i, NULL, lights);
            count_max = oms_max(count_max, count);
        }
        // Only the sparks of the ore shine, not the wood
        if (kind == PARTICLE_GATHERING) {
            TEST_EQUALS(count_max, 0);
            continue;
        }
        TEST_EQUALS(count_max > 0, PARTICLE_DEFAULTS[kind].glow != 0 && PARTICLE_DEFAULTS[kind].is_illuminating != 0);
    }

    // One light for a small fire, a large one is split
    ParticleEmitter emitter = particle_test_emitter(PARTICLE_FIRE);
    TEST_EQUALS(particle_emitter_lights(&emitter, camera, 5.0, NULL, lights), 1);
    TEST_TRUE(lights[0].position[1] > emitter.position[1]);
    emitter = particle_test_emitter(PARTICLE_GROUND_FIRE);
    TEST_EQUALS(particle_emitter_lights(&emitter, camera, 5.0, NULL, lights), 4);
    TEST_EQUALS_WITH_DELTA(lights[0].position[0], emitter.position[0] - 2.5f, 0.6f);
    TEST_EQUALS_WITH_DELTA(lights[3].position[2], emitter.position[2] + 2.5f, 0.6f);

    emitter.state.is_illuminating = 0;
    TEST_EQUALS(particle_emitter_lights(&emitter, camera, 5.0, NULL, lights), 0);

    // Bursts flash + are dark afterwards
    emitter = particle_test_emitter(PARTICLE_SPARKS);
    emitter.state.burst = 4.0f;
    emitter.state.life = 1.0f;
    TEST_TRUE(particle_emitter_lights(&emitter, camera, 8.1, NULL, lights) > 0);
    TEST_EQUALS(particle_emitter_lights(&emitter, camera, 10.0, NULL, lights), 0);

    // Not visible anymore
    const f32 far_camera[3] = { 200.0f, 3.0f, -7.0f };
    TEST_EQUALS(particle_emitter_lights(&emitter, far_camera, 8.1, NULL, lights), 0);
}

static void test_particle_emitter_fade() {
    const f32 ranges[] = { 5.0f, 12.0f, 60.0f, 120.0f };
    for (int32 i = 0; i < ARRAY_COUNT(ranges); ++i) {
        ParticleEmitter emitter = particle_test_emitter(PARTICLE_GROUND_FIRE);
        emitter.state.range = ranges[i];
        const f32 border = particle_area_radius(&emitter.state) * emitter.scale;

        // Walks away from the center until the end of the range
        bool is_falling = true;
        f32 step_max = 0.0f;
        f32 previous = 1.0f;
        for (f32 distance = 0.0f; distance <= border + ranges[i] + 0.2f; distance += 0.1f) {
            const f32 camera[3] = { emitter.position[0] + distance, emitter.position[1], emitter.position[2] };
            const f32 fade = particle_emitter_fade(&emitter, camera);
            is_falling &= fade <= previous;
            step_max = oms_max(step_max, previous - fade);
            previous = fade;
        }
        TEST_TRUE(is_falling);
        TEST_EQUALS_WITH_DELTA(previous, 0.0f, 0.0001f);

        // No jump within 10 cm + the nearest part of the range isn't faded
        TEST_TRUE(step_max < 0.08f);
        const f32 near_camera[3] = { emitter.position[0] + border + 0.35f * ranges[i], emitter.position[1], emitter.position[2] };
        TEST_EQUALS_WITH_DELTA(particle_emitter_fade(&emitter, near_camera), 1.0f, 0.0001f);

        // Dense emitters also start slowly
        const f32 far_camera[3] = { emitter.position[0] + border + ranges[i] * 0.97f, emitter.position[1], emitter.position[2] };
        TEST_TRUE(particle_emitter_fade(&emitter, far_camera) < 0.01f);
    }
}

// Bubbles in a liquid pop at its surface + ignore the weather, above a liquid they fly with the wind
static void test_particle_emitter_bubbles() {
    static WindHistory wind;
    memset(&wind, 0, sizeof(wind));
    const f64 frame = 1.0 / 60.0;
    f64 time = 1000.0;
    for (int32 i = 0; i < 900; ++i, time += frame) {
        wind_history_update(&wind, time, 6.0f, 0.0f);
    }
    time -= frame;

    ParticleEmitter emitter = particle_test_emitter(PARTICLE_BUBBLES);
    emitter.state.rate = 200.0f;
    emitter.scale = 1.5f;

    // Air
    TEST_TRUE(particle_test_center_x(&emitter, time, &wind) > 3.0f);

    // The surface is 2 m above the emitter. Tilted: they still rise straight up
    emitter.is_in_liquid = true;
    emitter.liquid_surface = emitter.position[1] + 2.0f;
    emitter.rotation[0] = 0.7071f;
    emitter.rotation[3] = 0.7071f;
    TEST_EQUALS_WITH_DELTA(particle_test_center_x(&emitter, time, &wind), 0.0f, 0.2f);

    for (int32 limited = 0; limited < 2; ++limited) {
        emitter.state.is_surface_limited = (byte) limited;
        const int32 count = particle_emitter_particles(
            &emitter, emitter.position, time, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX, NULL, &wind
        );
        TEST_TRUE(count > 200);

        bool is_valid = true;
        int32 above = 0;
        f32 top = 0.0f;
        for (int32 i = 0; i < count; ++i) {
            const Particle* const particle = &particle_test_particles[0][i];
            const uint32 flags = (uint32) particle->params[1];
            const bool is_above = particle->position[1] >= emitter.liquid_surface;
            above += is_above;
            top = oms_max(top, particle->position[1] + particle->position[3]);

            // Only soap bubbles have rainbow colors
            is_valid &= (flags & PARTICLE_FLAG_BUBBLE) != 0;
            is_valid &= ((flags & PARTICLE_FLAG_SUBMERGED) != 0) != is_above;
            is_valid &= particle->params[2] == (is_above ? 1.0f : 0.0f);
        }
        TEST_TRUE(is_valid);
        TEST_EQUALS(above > 0, !limited);
        TEST_EQUALS(top <= emitter.liquid_surface + 0.001f, limited != 0);
        TEST_TRUE(top > emitter.liquid_surface - 0.3f);

        // The camera decides which particles are behind the surface
        const int32 behind = particles_surface_split(particle_test_particles[0], count, false);
        TEST_EQUALS(behind, count - above);
        TEST_EQUALS(particles_surface_split(particle_test_particles[0], count, true), above);
        for (int32 i = 0; i < count; ++i) {
            is_valid &= (((uint32) particle_test_particles[0][i].params[1] & PARTICLE_FLAG_SUBMERGED) != 0) == (i >= above);
        }
        TEST_TRUE(is_valid);
    }
}

// Leaves swing to the ground, lie there flat + without a movement and have the shape + look of their type
static void test_particle_emitter_leaves() {
    // The table of the types + the default settings have the same values
    ParticleEmitterState state = {};
    particle_emitter_state_kind_set(&state, PARTICLE_LEAVES);
    ParticleEmitterState leaf_state = state;
    particle_emitter_state_leaf_set(&leaf_state, PARTICLE_LEAF_TREE);
    TEST_MEMORY_EQUALS(&state, &leaf_state, sizeof(state));

    for (int32 leaf = 0; leaf < PARTICLE_LEAF_COUNT; ++leaf) {
        particle_emitter_state_leaf_set(&state, leaf);

        ParticleEmitter emitter = particle_test_emitter(PARTICLE_LEAVES);
        emitter.state = state;
        TEST_EQUALS((int32) emitter.state.leaf, leaf);
        emitter.state.rate = 200.0f;
        emitter.state.weather_wind = 0;
        emitter.state.wind = 2.0f;

        const f64 step = 0.001;
        int32 count[2];
        for (int32 i = 0; i < 2; ++i) {
            count[i] = particle_emitter_particles(
                &emitter, emitter.position, 1000.0 + (f64) i * step,
                particle_test_particles[i], PARTICLE_EMITTER_PARTICLES_MAX
            );
        }
        TEST_TRUE(count[0] > 500);

        bool is_valid = true;
        int32 grounded = 0;
        int32 blossoms = 0;
        for (int32 i = 0; i < count[0]; ++i) {
            const Particle* const particle = &particle_test_particles[0][i];
            const uint32 flags = (uint32) particle->params[1];
            const int32 shape = (int32) ((flags / PARTICLE_FLAG_LEAF_SHAPE) & 3);
            const f32 y = particle->position[1] - emitter.position[1];

            is_valid &= (flags & PARTICLE_FLAG_LEAF) != 0;
            is_valid &= shape == leaf || (leaf == PARTICLE_LEAF_CHERRY_BLOSSOM && shape == PARTICLE_LEAF_SHAPE_BLOSSOM);
            is_valid &= y >= 0.0f && y <= emitter.state.height + 0.001f;
            blossoms += shape == PARTICLE_LEAF_SHAPE_BLOSSOM;

            // The same leaf a moment later: the way of a millisecond in the air, none on the ground
            for (int32 k = 0; k < count[1]; ++k) {
                const Particle* const next = &particle_test_particles[1][k];
                const f32 x = next->position[0] - particle->position[0];
                const f32 z = next->position[2] - particle->position[2];
                if (next->color[0] != particle->color[0] || next->color[1] != particle->color[1] || x * x + z * z > 0.0004f) {
                    continue;
                }

                if (particle->params[2] == 0.0f && particle->params[3] == 0.0f) {
                    is_valid &= y < 0.02f && memcmp(next->position, particle->position, sizeof(particle->position)) == 0;
                    ++grounded;
                }
                break;
            }
        }
        TEST_TRUE(is_valid);
        TEST_TRUE(grounded > count[0] / 10 && grounded < count[0]);
        TEST_EQUALS(blossoms > 0, leaf == PARTICLE_LEAF_CHERRY_BLOSSOM);
    }
}

static void test_particles_sort() {
    static Particle particles[2 * PARTICLE_EMITTER_PARTICLES_MAX];
    static Particle sorted[2 * PARTICLE_EMITTER_PARTICLES_MAX];
    static uint32 order[4 * PARTICLE_EMITTER_PARTICLES_MAX];
    const f32 camera[3] = { 12.0f, 3.0f, -7.0f };

    // The fog is behind the fire but its particles are the last ones
    const ParticleEmitter fire = particle_test_emitter(PARTICLE_GROUND_FIRE);
    ParticleEmitter fog = particle_test_emitter(PARTICLE_FOG);
    fog.position[0] = fire.position[0] + 2.0f * (fire.position[0] - camera[0]);
    fog.position[2] = fire.position[2] + 2.0f * (fire.position[2] - camera[2]);
    int32 count = particle_emitter_particles(&fire, camera, 30.0, particles, PARTICLE_EMITTER_PARTICLES_MAX);
    const int32 fire_count = count;
    count += particle_emitter_particles(&fog, camera, 30.0, particles + count, PARTICLE_EMITTER_PARTICLES_MAX);
    TEST_TRUE(fire_count > 100 && count > fire_count);

    particles_sort(particles, count, camera, order, sorted);

    bool is_sorted = true;
    f32 previous = 0.0f;
    f32 sum[2] = {};
    for (int32 i = 0; i < count; ++i) {
        const f32 x = sorted[i].position[0] - camera[0];
        const f32 y = sorted[i].position[1] - camera[1];
        const f32 z = sorted[i].position[2] - camera[2];
        const f32 distance = sqrtf(x * x + y * y + z * z);
        is_sorted &= !i || distance <= previous * 1.005f;
        previous = distance;
        sum[0] += particles[i].position[0];
        sum[1] += sorted[i].position[0];
    }
    TEST_TRUE(is_sorted);

    // Nothing is missing
    TEST_EQUALS_WITH_DELTA(sum[0] / (f32) count, sum[1] / (f32) count, 0.01f);
    TEST_TRUE(((uint32) sorted[0].params[1] & PARTICLE_FLAG_FOG) != 0);
    TEST_TRUE(((uint32) sorted[count - 1].params[1] & PARTICLE_FLAG_FLAME) != 0);

    particles_sort(particles, 0, camera, order, sorted);
}

// Large skills light up the scenery, the light follows the one of their parts
static void test_particle_spell_scenery_light() {
    const f32 camera[3] = { 12.0f, 3.0f, -7.0f };
    int32 reaching = 0;

    for (int32 skill = 0; skill < PARTICLE_SKILL_COUNT; ++skill) {
        const ParticleSkillLook* const look = &PARTICLE_SKILL_LOOKS[skill];
        ParticleEmitter emitter = particle_test_emitter(PARTICLE_SKILL);
        particle_emitter_state_skill_set(&emitter.state, skill);

        bool is_lit = false;
        bool is_valid = true;
        for (int32 i = 0; i < 200; ++i) {
            EmitterLight lights[PARTICLE_EMITTER_LIGHTS_MAX];
            const f64 time = 20.0 + (f64) look->burst * (f64) i / 200.0;
            const int32 count = particle_emitter_lights(&emitter, camera, time, NULL, lights);

            f32 brightest = 0.0f;
            for (int32 j = 0; j < count; ++j) {
                brightest = oms_max(brightest, lights[j].color[0] + lights[j].color[1] + lights[j].color[2]);
            }

            EmitterLight light = {};
            const bool has_light = particle_spell_scenery_light(&emitter, lights, count, &light);
            is_lit |= has_light;
            is_valid &= has_light == (look->light_reach > 0.0f && brightest > 0.0f);
            if (has_light) {
                // Brightness next to the light
                const f32 center = (light.color[0] + light.color[1] + light.color[2]) / (1.0f + light.softness);
                is_valid &= fabsf(center - brightest * PARTICLE_SPELL_SCENERY_BRIGHTNESS) < 0.01f * brightest;
                is_valid &= light.range <= PARTICLE_SPELL_SCENERY_REACH_MAX && light.position[1] > emitter.position[1];
            }
        }

        // A skill without light can't light up the scenery
        TEST_TRUE(look->light_reach <= 0.0f || look->glow);
        TEST_TRUE(is_valid);
        TEST_EQUALS(is_lit, look->light_reach > 0.0f);
        reaching += look->light_reach > 0.0f;
    }
    TEST_TRUE(reaching > 0 && reaching < PARTICLE_SKILL_COUNT);

    // The user turned the light of the emitter off
    ParticleEmitter emitter = particle_test_emitter(PARTICLE_METEOR);
    emitter.state.is_illuminating = 0;
    EmitterLight lights[PARTICLE_EMITTER_LIGHTS_MAX];
    EmitterLight light;
    TEST_FALSE(particle_spell_scenery_light(&emitter, lights, particle_emitter_lights(&emitter, camera, 21.0, NULL, lights), &light));
}

static void test_particle_emitter_lights_move() {
    const f32 camera[3] = { 12.0f, 3.0f, -7.0f };
    const int32 kinds[] = { PARTICLE_ORBS, PARTICLE_FIREFLIES, PARTICLE_MAGIC, PARTICLE_SPARKS };

    for (int32 i = 0; i < (int32) ARRAY_COUNT(kinds); ++i) {
        const ParticleEmitter emitter = particle_test_emitter(kinds[i]);

        bool is_on_particle = true;
        bool is_smooth = true;
        int32 count_max = 0;
        f32 way = 0.0f;
        f32 previous_sum = -1.0f;
        for (int32 frame = 0; frame < 300; ++frame) {
            const f64 time = 20.0 + (f64) frame * 0.01;
            EmitterLight lights[PARTICLE_EMITTER_LIGHTS_MAX];
            const int32 count = particle_emitter_lights(&emitter, camera, time, NULL, lights);
            count_max = oms_max(count_max, count);

            // Every light is exactly at a visible particle
            const int32 particles = particle_emitter_particles(
                &emitter, camera, time, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
            );
            f32 sum = 0.0f;
            for (int32 j = 0; j < count; ++j) {
                bool is_found = false;
                for (int32 k = 0; k < particles && !is_found; ++k) {
                    is_found = memcmp(lights[j].position, particle_test_particles[0][k].position, sizeof(lights[j].position)) == 0;
                }
                is_on_particle &= is_found;
                sum += lights[j].color[0] + lights[j].color[1] + lights[j].color[2];
            }

            // New + old particles fade -> the brightness doesn't jump, only sparks start with their full brightness
            if (previous_sum >= 0.0f && kinds[i] != PARTICLE_SPARKS) {
                is_smooth &= fabsf(sum - previous_sum) < 0.35f * emitter.state.light_brightness;
            }
            previous_sum = sum;

            EmitterLight next[PARTICLE_EMITTER_LIGHTS_MAX];
            if (count && particle_emitter_lights(&emitter, camera, time + 0.001, NULL, next) >= count) {
                const f32 x = next[count - 1].position[0] - lights[count - 1].position[0];
                const f32 y = next[count - 1].position[1] - lights[count - 1].position[1];
                way += fabsf(x) + fabsf(y);
            }
        }

        TEST_TRUE(is_on_particle);
        TEST_TRUE(is_smooth);
        TEST_TRUE(count_max > 1 && count_max <= PARTICLE_EMITTER_LIGHTS_MAX);
        TEST_TRUE(way > 0.0f);
    }
}

// Every step is one burst next to the center, everything falls back to the ground + stays there
static void test_particle_emitter_footsteps() {
    const int32 kinds[] = { PARTICLE_FOOTSTEPS, PARTICLE_FOOTSTEPS_MUD, PARTICLE_FOOTSTEPS_SNOW };

    for (int32 i = 0; i < (int32) ARRAY_COUNT(kinds); ++i) {
        ParticleEmitter emitter = particle_test_emitter(kinds[i]);
        emitter.state.burst = 2.0f;
        emitter.state.variation = 0.0f;
        const f32 life = emitter.state.life;

        f32 side[2] = {};
        for (int32 step = 0; step < 2; ++step) {
            const f64 start = 1000.0 + 2.0 * (f64) step;

            // All particles of a step start + end together
            const int32 count = particle_emitter_particles(
                &emitter, emitter.position, start + 0.01, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
            );
            TEST_EQUALS_WITH_DELTA((f32) count, emitter.state.rate * emitter.state.burst, 1.5f);
            TEST_EQUALS(particle_emitter_particles(
                &emitter, emitter.position, start + (f64) life + 0.01, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
            ), 0);

            particle_emitter_particles(
                &emitter, emitter.position, start + 0.01, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
            );
            for (int32 j = 0; j < count; ++j) {
                side[step] += (particle_test_particles[0][j].position[0] - emitter.position[0]) / (f32) count;
            }

            // Nothing sinks into the ground, only some of the particles leave it
            bool is_valid = true;
            int32 clouds = 0;
            f32 top = 0.0f;
            f32 back = 0.0f;
            for (f32 age = 0.0f; age < life; age += 0.05f) {
                const int32 alive = particle_emitter_particles(
                    &emitter, emitter.position, start + (f64) age, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
                );
                clouds = 0;
                back = 0.0f;
                for (int32 j = 0; j < alive; ++j) {
                    const Particle* const particle = &particle_test_particles[0][j];
                    const f32 y = particle->position[1] - emitter.position[1];
                    is_valid &= y >= -0.0001f && y < 1.0f;
                    top = oms_max(top, y);
                    clouds += !((uint32) particle->params[1] & PARTICLE_FLAG_SOLID);
                    back += (particle->position[2] - emitter.position[2]) / (f32) alive;
                }
            }
            TEST_TRUE(is_valid);
            TEST_TRUE(top > 0.05f);
            TEST_TRUE(back < 0.0f);
            TEST_EQUALS(clouds > 0, kinds[i] != PARTICLE_FOOTSTEPS_MUD);

            // Grains, clumps + mud lie still at the end
            const int32 end_count = particle_emitter_particles(
                &emitter, emitter.position, start + (f64) life - 0.02, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
            );
            bool is_landed = end_count > 0;
            for (int32 j = 0; j < end_count; ++j) {
                const Particle* const particle = &particle_test_particles[0][j];
                const uint32 flags = (uint32) particle->params[1];
                is_landed &= !(flags & PARTICLE_FLAG_SOLID)
                    || (fabsf(particle->position[1] - emitter.position[1]) < 0.001f && !(flags & PARTICLE_FLAG_STREAK));
            }
            TEST_TRUE(is_landed);
        }

        // Left + right foot
        TEST_TRUE(side[0] * side[1] < 0.0f);
        TEST_TRUE(fabsf(side[0] - side[1]) > PARTICLE_EMITTER_STEP_SIDE);

        // 0 is the shortest time between two steps, not a continuous stream
        emitter.state.burst = 0.0f;
        TEST_TRUE(particle_emitter_particles(
            &emitter, emitter.position, 1000.05, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
        ) > 0);
    }
}

// Drops, smoke trails + bolts consist of whole groups, a group belongs together
static void test_particle_emitter_groups() {
    // The parts of a bolt touch each other from the emitter up to the full height
    ParticleEmitter emitter = particle_test_emitter(PARTICLE_LIGHTNING);
    bool is_found = false;
    for (int32 frame = 0; frame < 200 && !is_found; ++frame) {
        const int32 count = particle_emitter_particles(
            &emitter, emitter.position, 1000.0 + 0.05 * (f64) frame, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
        );
        TEST_EQUALS(count % particle_group_size(PARTICLE_LIGHTNING), 0);
        if (!count) {
            continue;
        }
        is_found = true;

        // The newest particle is the first one -> the bolt follows its branch from the top to the bottom
        const Particle* const bolt = &particle_test_particles[0][PARTICLE_EMITTER_BRANCH_PARTS];
        const Particle* const bottom = &bolt[PARTICLE_EMITTER_BOLT_PARTS - 1];
        TEST_EQUALS_WITH_DELTA(bolt->position[1] + bolt->params[2], emitter.position[1] + emitter.state.height, 0.001f);
        TEST_EQUALS_WITH_DELTA(bottom->position[1] - bottom->params[2], emitter.position[1], 0.001f);
        for (int32 i = 1; i < PARTICLE_EMITTER_BOLT_PARTS; ++i) {
            TEST_EQUALS_WITH_DELTA(bolt[i].position[0] + bolt[i].params[0], bolt[i - 1].position[0] - bolt[i - 1].params[0], 0.001f);
            TEST_EQUALS_WITH_DELTA(bolt[i].position[1] + bolt[i].params[2], bolt[i - 1].position[1] - bolt[i - 1].params[2], 0.001f);
        }
    }
    TEST_TRUE(is_found);

    // One drop hangs at the ceiling or falls, its splash starts below it after that
    emitter = particle_test_emitter(PARTICLE_DRIPS);
    emitter.state.rate = 0.2f;
    bool is_valid = true;
    int32 hanging = 0;
    int32 rings = 0;
    for (int32 frame = 0; frame < 1000; ++frame) {
        const int32 count = particle_emitter_particles(
            &emitter, emitter.position, 1000.0 + 0.02 * (f64) frame, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
        );
        for (int32 i = 0; i < count; ++i) {
            const f32 y = particle_test_particles[0][i].position[1] - emitter.position[1];
            is_valid &= y >= 0.0f && y <= emitter.state.height + 0.001f;
            hanging += y > emitter.state.height - 0.001f;
            rings += ((uint32) particle_test_particles[0][i].params[1] & PARTICLE_FLAG_PLANE) != 0;
        }
    }
    TEST_TRUE(is_valid);
    TEST_TRUE(hanging > 0 && rings > 0);
}

// The animals always exist, they don't jump + stay together, also after a long time
static void test_particle_emitter_animals() {
    const int32 kinds[] = { PARTICLE_FLOCK, PARTICLE_SWARM };
    for (int32 i = 0; i < (int32) ARRAY_COUNT(kinds); ++i)
    for (byte type = 0; type < 2; ++type) {
        ParticleEmitter emitter = particle_test_emitter(kinds[i]);
        if (kinds[i] == PARTICLE_FLOCK) {
            particle_emitter_state_flock_set(&emitter.state, type);
        } else {
            particle_emitter_state_swarm_set(&emitter.state, type);
        }

        const f32 speed_max = 4.0f * emitter.state.speed;
        bool is_valid = true;
        for (int32 frame = 0; frame < 200; ++frame) {
            const f64 time = 500000.0 + 0.05 * (f64) frame;
            const int32 count = particle_emitter_particles(
                &emitter, emitter.position, time, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
            );
            const int32 next = particle_emitter_particles(
                &emitter, emitter.position, time + 0.02, particle_test_particles[1], PARTICLE_EMITTER_PARTICLES_MAX
            );
            is_valid &= count == (int32) emitter.state.rate && next == count;
            for (int32 k = 0; k < count; ++k) {
                f32 way2 = 0.0f;
                for (int32 axis = 0; axis < 3; ++axis) {
                    const f32 d = particle_test_particles[1][k].position[axis] - particle_test_particles[0][k].position[axis];
                    way2 += d * d;
                }
                is_valid &= way2 <= speed_max * speed_max * 0.02f * 0.02f;
                is_valid &= particle_test_particles[0][k].position[1] >= emitter.position[1];
            }
        }
        TEST_TRUE(is_valid);
    }
}

// The particles of a portal get closer to its center until they disappear
static void test_particle_emitter_portal() {
    ParticleEmitter emitter = particle_test_emitter(PARTICLE_PORTAL);
    emitter.state.variation = 0.0f;
    const int32 count = particle_emitter_particles(
        &emitter, emitter.position, 1000.0, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
    );
    TEST_TRUE(count > 100);

    // The last one is the disc
    TEST_TRUE(((uint32) particle_test_particles[0][count - 1].params[1] & PARTICLE_FLAG_PLANE) != 0);
    TEST_EQUALS_WITH_DELTA(particle_test_particles[0][count - 1].position[3], emitter.state.spread, 0.001f);

    bool is_valid = true;
    f32 previous = 100.0f;
    for (int32 i = count - 2; i >= 0; --i) {
        const f32 x = particle_test_particles[0][i].position[0] - emitter.position[0];
        const f32 y = particle_test_particles[0][i].position[1] - emitter.position[1] - emitter.state.spread;
        const f32 distance = sqrtf(x * x + y * y);
        is_valid &= distance <= emitter.state.spread + 0.001f && (i == count - 2 || distance >= previous - 0.001f);
        previous = distance;
    }
    TEST_TRUE(is_valid);
}

/**
 * Checks all particles of a spell during several casts
 *
 * @param const ParticleEmitter* emitter Emitter
 *
 * @return void
 */
static void particle_test_spell(const ParticleEmitter* const emitter) {
    const f32 radius = particle_emitter_radius(emitter);
    bool is_valid = true;
    int32 count_max = 0;
    for (int32 frame = 0; frame < 300; ++frame) {
        const int32 count = particle_emitter_particles(
            emitter, emitter->position, 700.0 + 0.031 * (f64) frame, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
        );
        count_max = oms_max(count_max, count);
        for (int32 k = 0; k < count; ++k) {
            const Particle* const particle = &particle_test_particles[0][k];
            f32 distance2 = 0.0f;
            for (int32 axis = 0; axis < 3; ++axis) {
                const f32 d = particle->position[axis] - emitter->position[axis];
                distance2 += d * d;
                is_valid &= particle->color[axis] >= 0.0f && particle->color[axis] < 50.0f;
            }
            const uint32 sprite = ((uint32) particle->params[1] >> 14) & 31;
            is_valid &= distance2 <= radius * radius && particle->color[3] > 0.0f && particle->color[3] <= 1.0f
                && sprite < PARTICLE_SPRITE_COUNT && !isnan(particle->params[0] + particle->params[2] + particle->params[3]);
        }
    }
    TEST_TRUE(is_valid);
    TEST_TRUE(count_max > 1 && count_max < 600);
}

// Every type is different, stays in the radius, the lights are the ones of the settings
static void test_particle_spell_variants() {
    for (int32 i = 0; i < (int32) ARRAY_COUNT(PARTICLE_VARIANT_LOOKS); ++i) {
        const ParticleVariantLook* const look = &PARTICLE_VARIANT_LOOKS[i];
        TEST_TRUE((PARTICLE_SPELL_BITS >> look->kind) & 1U);
        if (look->variant == 0) {
            TEST_EQUALS(PARTICLE_DEFAULTS[look->kind].color_start, look->color_start);
            TEST_EQUALS(PARTICLE_DEFAULTS[look->kind].color_end, look->color_end);
        }

        ParticleEmitter emitter = particle_test_emitter(look->kind);
        particle_emitter_state_variant_set(&emitter.state, look->variant);
        TEST_EQUALS((int32) emitter.state.variant, (int32) look->variant);
        TEST_EQUALS(emitter.state.color_start, look->color_start);
        particle_test_spell(&emitter);
    }

    // An unknown type changes nothing
    ParticleEmitterState state = PARTICLE_DEFAULTS[PARTICLE_STATUS];
    particle_emitter_state_variant_set(&state, PARTICLE_STATUS_COUNT);
    TEST_MEMORY_EQUALS(&state, &PARTICLE_DEFAULTS[PARTICLE_STATUS], sizeof(state));
}

// Every skill can be seen during its whole duration, the first one has the default settings
static void test_particle_skills() {
    ParticleEmitterState state = PARTICLE_DEFAULTS[PARTICLE_SKILL];
    particle_emitter_state_variant_set(&state, 0);
    TEST_MEMORY_EQUALS(&state, &PARTICLE_DEFAULTS[PARTICLE_SKILL], sizeof(state));
    particle_emitter_state_variant_set(&state, PARTICLE_SKILL_COUNT);
    TEST_MEMORY_EQUALS(&state, &PARTICLE_DEFAULTS[PARTICLE_SKILL], sizeof(state));

    for (int32 skill = 0; skill < PARTICLE_SKILL_COUNT; ++skill) {
        ParticleEmitter emitter = particle_test_emitter(PARTICLE_SKILL);
        particle_emitter_state_variant_set(&emitter.state, skill);
        TEST_EQUALS((int32) emitter.state.variant, skill);
        TEST_TRUE(emitter.state.burst >= emitter.state.life);
        particle_test_spell(&emitter);

        // Strange settings
        const f32 rate = emitter.state.rate;
        for (int32 strange = 0; strange < 4; ++strange) {
            particle_emitter_state_variant_set(&emitter.state, skill);
            emitter.state.rate = strange == 0 ? 2000.0f : (strange == 1 ? 1.0f : rate);
            emitter.state.life = strange == 2 ? 0.1f : (strange == 3 ? 20.0f : emitter.state.life);
            emitter.state.spread = strange == 2 ? 0.0f : emitter.state.spread;
            emitter.state.height = strange == 2 ? 0.1f : (strange == 3 ? 40.0f : emitter.state.height);
            const f32 radius = particle_emitter_radius(&emitter);
            bool is_valid = true;
            for (int32 frame = 0; frame < 60; ++frame) {
                const int32 count = particle_emitter_particles(
                    &emitter, emitter.position, 700.0 + 0.137 * (f64) frame, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
                );
                for (int32 k = 0; k < count; ++k) {
                    f32 distance2 = 0.0f;
                    for (int32 axis = 0; axis < 3; ++axis) {
                        const f32 d = particle_test_particles[0][k].position[axis] - emitter.position[axis];
                        distance2 += d * d;
                    }

                    // Not a number is also not in the radius
                    is_valid &= distance2 <= radius * radius;
                }
            }
            TEST_TRUE(is_valid);
        }

        ParticleEffect effect = {};
        effect.start = 1234.5;
        effect.strength = 1.0f;
        effect.kind = PARTICLE_SKILL;
        effect.variant = (byte) skill;
        int32 count_max = 0;
        int32 dark = 0;
        const f64 life = (f64) PARTICLE_SKILL_LOOKS[skill].life;
        TEST_FALSE(particle_effect_emitter(&effect, effect.start + life + 0.1, &emitter));
        for (f64 age = 0.05; age < 0.9 * life; age += 0.05) {
            TEST_TRUE(particle_effect_emitter(&effect, effect.start + age, &emitter));
            const int32 count = particle_emitter_particles(
                &emitter, emitter.position, effect.start + age, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
            );
            count_max = oms_max(count_max, count);
            dark += count == 0;
        }
        TEST_TRUE(count_max > 5);
        TEST_TRUE(dark <= 2);
    }
}

// Number of particles + highest distance to the effect in a direction, false = a value isn't valid or outside of the radius
static bool particle_test_effect_measure(
    const ParticleEffect* const effect, f64 age, int32* const count, f32 min[3], f32 max[3]
) {
    ParticleEmitter emitter;
    *count = 0;
    if (!particle_effect_emitter(effect, effect->start + age, &emitter)) {
        return false;
    }

    const f32 radius = particle_emitter_radius(&emitter);
    *count = particle_emitter_particles(
        &emitter, emitter.position, effect->start + age, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
    );
    bool is_valid = true;
    for (int32 axis = 0; axis < 3; ++axis) {
        min[axis] = 1000.0f;
        max[axis] = -1000.0f;
    }
    for (int32 i = 0; i < *count; ++i) {
        const f32* const position = particle_test_particles[0][i].position;
        is_valid &= sqrtf(position[0] * position[0] + position[1] * position[1] + position[2] * position[2]) <= radius
            && position[3] > 0.0f && position[3] < radius;
        for (int32 axis = 0; axis < 3; ++axis) {
            min[axis] = oms_min(min[axis], position[axis] - position[3]);
            max[axis] = oms_max(max[axis], position[axis] + position[3]);
        }
    }

    return is_valid;
}

// A small projectile becomes a slow sun, a beam becomes thicker, the effect lasts until the slow projectile has hit
static void test_particle_skill_size() {
    ParticleEffect effect = {};
    effect.start = 1234.5;
    effect.strength = 1.0f;
    effect.kind = PARTICLE_SKILL;
    effect.variant = PARTICLE_SKILL_MISSILES;
    effect.affinity = PARTICLE_AFFINITY_FIRE;
    effect.shape = PARTICLE_SHAPE_PROJECTILE;

    int32 count;
    f32 min[3];
    f32 max[3];
    f32 normal[3];
    TEST_TRUE(particle_test_effect_measure(&effect, 0.6, &count, min, max));
    for (int32 axis = 0; axis < 3; ++axis) {
        normal[axis] = max[axis] - min[axis];
    }

    // 0 is the same as 1
    ParticleEmitter emitter;
    ParticleEffect same = effect;
    same.size = 1.0f;
    same.speed = 1.0f;
    static Particle others[PARTICLE_EMITTER_PARTICLES_MAX];
    TEST_TRUE(particle_effect_emitter(&same, same.start + 0.6, &emitter));
    TEST_EQUALS(particle_emitter_particles(&emitter, emitter.position, same.start + 0.6, others, PARTICLE_EMITTER_PARTICLES_MAX), count);
    TEST_MEMORY_EQUALS(others, particle_test_particles[0], sizeof(others[0]) * (size_t) count);

    // 1.7 of 7 units after 1 second with a fifth of the speed, the orb is above the ground
    effect.size = 7.0f;
    effect.speed = 0.2f;
    TEST_TRUE(particle_test_effect_measure(&effect, 1.0, &count, min, max));
    TEST_TRUE(max[0] - min[0] > 3.0f * normal[0]);
    TEST_TRUE(max[0] - min[0] > 2.8f && max[2] < 6.5f);
    ParticleEffect fast = effect;
    fast.speed = 1.0f;
    TEST_TRUE(particle_test_effect_measure(&fast, 1.0, &count, min, max));
    TEST_TRUE(max[2] > 7.0f);

    // The slow one needs about 3 seconds + its hit is as long as usual
    TEST_TRUE(particle_test_effect_measure(&effect, 4.0, &count, min, max));
    TEST_TRUE(count > 20);
    TEST_FALSE(particle_effect_emitter(&effect, effect.start + 6.0, &emitter));

    // Beam
    effect.shape = PARTICLE_SHAPE_BEAM;
    effect.speed = 1.0f;
    effect.size = 1.0f;
    TEST_TRUE(particle_test_effect_measure(&effect, 1.0, &count, min, max));
    normal[1] = max[1] - min[1];
    effect.size = 6.0f;
    TEST_TRUE(particle_test_effect_measure(&effect, 1.0, &count, min, max));
    TEST_TRUE(max[1] - min[1] > 2.0f * normal[1]);

    // The longest pieces of the settings, every skill + shape remains valid
    static CONSTEXPR f32 FACTORS[][2] = { {0.3f, 3.0f}, {3.0f, 0.5f}, {8.0f, 0.15f} };
    int32 count_max = 0;
    for (int32 skill = 0; skill < PARTICLE_SKILL_COUNT; ++skill) {
        for (int32 shape = 0; shape < PARTICLE_SHAPE_COUNT; ++shape) {
            // The shapes don't depend on the skill, every one is tested with a part of the skills
            if (shape && (skill + shape) % 8) {
                continue;
            }

            for (int32 i = 0; i < (int32) ARRAY_COUNT(FACTORS); ++i) {
                effect.variant = (byte) skill;
                effect.shape = (byte) shape;
                effect.affinity = (byte) ((skill + i) % PARTICLE_AFFINITY_COUNT);
                effect.size = FACTORS[i][0];
                effect.speed = FACTORS[i][1];
                TEST_TRUE(particle_effect_emitter(&effect, effect.start + 0.1, &emitter));
                ParticleEmitterState prepared = emitter.state;
                particle_emitter_state_prepare(&prepared);
                TEST_TRUE(prepared.life >= emitter.state.life);

                bool is_valid = true;
                int32 most = 0;
                for (int32 k = 1; k < 16; ++k) {
                    is_valid &= particle_test_effect_measure(&effect, (f64) prepared.life * (f64) k / 17.0, &count, min, max);
                    most = oms_max(most, count);
                }
                TEST_TRUE(is_valid);
                TEST_TRUE(most > 5);
                count_max = oms_max(count_max, most);
                TEST_FALSE(particle_effect_emitter(&effect, effect.start + (f64) prepared.life + 0.1, &emitter));
            }
        }
    }
    TEST_TRUE(count_max < 1900);
}

// Every skill has every shape: visible, finite, in the radius, not too many particles, the end of an effect is dark
static void test_particle_skill_shapes() {
    int32 count_max = 0;
    for (int32 skill = 0; skill < PARTICLE_SKILL_COUNT; ++skill) {
        for (int32 shape = 1; shape < PARTICLE_SHAPE_COUNT; ++shape) {
            ParticleEffect effect = {};
            effect.start = 1234.5;
            effect.strength = 1.0f;
            effect.yaw = 0.7f;
            effect.kind = PARTICLE_SKILL;
            effect.variant = (byte) skill;
            effect.shape = (byte) shape;

            // The default settings + other ones
            // The other ones only change the places of the parts, a part of the skills is enough
            for (int32 other = 0; other < (skill % 4 ? 1 : 3); ++other) {
                effect.distance = other == 1 ? 20.0f : (other == 2 ? 0.5f : 0.0f);
                effect.parts = other == 1 ? 12 : (other == 2 ? 1 : 0);

                ParticleEmitter emitter;
                TEST_TRUE(particle_effect_emitter(&effect, effect.start + 0.1, &emitter));
                TEST_EQUALS((int32) emitter.state.shape, shape);
                TEST_EQUALS(emitter.state.color_start, PARTICLE_SKILL_LOOKS[skill].color_start);
                const f64 life = (f64) emitter.state.life;
                const f32 radius = particle_emitter_radius(&emitter);
                TEST_FALSE(particle_effect_emitter(&effect, effect.start + life + 0.1, &emitter));

                int32 most = 0;
                int32 dark = 0;
                int32 frames = 0;
                bool is_valid = true;
                for (f64 age = 0.05; age < 0.85 * life; age += other ? 0.25 : 0.12) {
                    ++frames;
                    is_valid &= particle_effect_emitter(&effect, effect.start + age, &emitter);
                    const int32 count = particle_emitter_particles(
                        &emitter, emitter.position, effect.start + age, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
                    );
                    most = oms_max(most, count);
                    dark += count == 0;
                    for (int32 i = 0; i < count; ++i) {
                        const Particle* const particle = &particle_test_particles[0][i];
                        const f32 distance = sqrtf(
                            particle->position[0] * particle->position[0] + particle->position[1] * particle->position[1]
                                + particle->position[2] * particle->position[2]
                        );

                        // Not a number is also not in the radius
                        is_valid &= distance <= radius && particle->position[3] > 0.0f && particle->position[3] < radius
                            && particle->color[0] >= 0.0f && particle->color[1] >= 0.0f && particle->color[2] >= 0.0f;
                    }

                    if (frames % 4) {
                        continue;
                    }
                    EmitterLight lights[PARTICLE_EMITTER_LIGHTS_MAX];
                    is_valid &= particle_spell_lights(&emitter, emitter.position, effect.start + age, lights) <= PARTICLE_EMITTER_LIGHTS_MAX;
                }
                TEST_TRUE(is_valid);

                // A short flash of lightning can be over before the pause
                TEST_TRUE(most > (other == 2 ? 1 : 10));
                TEST_TRUE(dark <= (other ? 4 * frames / 5 : 2 * frames / 5));
                if (!other) {
                    count_max = oms_max(count_max, most);
                }
            }
        }
    }
    TEST_TRUE(count_max < 1800);

    // Without a shape nothing changes, the colors of the user remain
    ParticleEmitterState state = PARTICLE_DEFAULTS[PARTICLE_SKILL];
    state.color_start = 0x123456;
    particle_emitter_state_shape_set(&state, PARTICLE_SHAPE_FAN);
    TEST_EQUALS_WITH_DELTA(state.life, PARTICLE_SHAPE_LOOKS[PARTICLE_SHAPE_FAN].life, 0.001f);
    TEST_EQUALS_WITH_DELTA(particle_shape_distance(&state), PARTICLE_SHAPE_LOOKS[PARTICLE_SHAPE_FAN].distance, 0.001f);
    particle_emitter_state_shape_set(&state, PARTICLE_SHAPE_COUNT);
    TEST_EQUALS((int32) state.shape, (int32) PARTICLE_SHAPE_FAN);
    particle_emitter_state_shape_set(&state, PARTICLE_SHAPE_OWN);
    TEST_EQUALS(state.color_start, 0x123456U);
    state.color_start = PARTICLE_DEFAULTS[PARTICLE_SKILL].color_start;
    TEST_MEMORY_EQUALS(&state, &PARTICLE_DEFAULTS[PARTICLE_SKILL], sizeof(state));

    // Nothing is outside of the limit box
    ParticleEmitter emitter = particle_test_emitter(PARTICLE_SKILL);
    particle_emitter_state_shape_set(&emitter.state, PARTICLE_SHAPE_SKY_AREA);
    emitter.state.limit_height = 2.0f;
    bool is_inside = true;
    for (int32 frame = 0; frame < 40; ++frame) {
        const int32 count = particle_emitter_particles(
            &emitter, emitter.position, 0.1 * (f64) frame, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
        );
        for (int32 i = 0; i < count; ++i) {
            is_inside &= particle_test_particles[0][i].position[1] <= emitter.position[1] + 2.01f * emitter.scale;
        }
    }
    TEST_TRUE(is_inside);
}

// Every element with every shape + the own effect: visible, finite, in the radius, not too many particles
// An aura never ends, it is close to the ground + stays at the figure, nothing jumps if the figure turns
static void test_particle_skill_aura() {
    static ParticleTracks tracks;
    int32 count_max = 0;
    for (int32 skill = 0; skill < PARTICLE_SKILL_COUNT; ++skill) {
        ParticleEmitter emitter = particle_test_emitter(PARTICLE_SKILL);
        particle_emitter_state_skill_set(&emitter.state, skill);
        particle_emitter_state_shape_set(&emitter.state, PARTICLE_SHAPE_AURA);
        emitter.state.is_attached = 1;

        const f32 camera[3] = { 0.0f, 3.0f, -5.0f };
        const f32 radius = particle_emitter_radius(&emitter);
        bool is_valid = true;
        for (f64 time = 5000.0; time < 5013.0; time += 0.37) {
            const int32 count = particle_emitter_particles(
                &emitter, camera, time, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
            );
            is_valid &= count > 25;
            count_max = oms_max(count_max, count);
            for (int32 i = 0; i < count; ++i) {
                const f32* const position = particle_test_particles[0][i].position;
                is_valid &= sqrtf(position[0] * position[0] + position[1] * position[1] + position[2] * position[2]) <= radius;
            }
        }
        TEST_TRUE(is_valid);

        const f32 place[3] = {};
        emitter.track = particle_tracks_update(&tracks, 5, 6000.0, place);
        const int32 before = particle_emitter_particles(&emitter, camera, 6000.0, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX);
        SINCOSF(0.6f, emitter.rotation[1], emitter.rotation[3]);
        const int32 after = particle_emitter_particles(&emitter, camera, 6000.0, particle_test_particles[1], PARTICLE_EMITTER_PARTICLES_MAX);
        TEST_EQUALS(before, after);
        TEST_MEMORY_EQUALS(particle_test_particles[0], particle_test_particles[1], sizeof(Particle) * before);

        // Nothing stays behind a figure that walks, a standing one has the same particles
        for (int32 kind = 0; kind < 2; ++kind) {
            if (kind) {
                emitter.state = PARTICLE_DEFAULTS[PARTICLE_AURA];
                particle_emitter_state_variant_set(&emitter.state, skill % PARTICLE_AURA_COUNT);
            }
            const f64 start = 7000.0 + 100.0 * (f64) skill + 50.0 * (f64) kind;
            emitter.position[0] = 0.0f;
            for (int32 frame = 0; frame < 60; ++frame) {
                emitter.position[0] = 0.15f * (f32) frame;
                emitter.track = particle_tracks_update(&tracks, 6, start + 0.05 * (f64) frame, emitter.position);
            }
            const f64 now = start + 0.05 * 59.0;
            const int32 walking = particle_emitter_particles(&emitter, emitter.position, now, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX);
            const f32 standing_place[3] = { emitter.position[0], 0.0f, 0.0f };
            emitter.track = particle_tracks_update(&tracks, 1000 + (uint32) (2 * skill + kind), now, standing_place);
            const int32 standing = particle_emitter_particles(&emitter, emitter.position, now, particle_test_particles[1], PARTICLE_EMITTER_PARTICLES_MAX);
            TEST_TRUE(standing > 0);
            TEST_EQUALS(walking, standing);
            TEST_MEMORY_EQUALS(particle_test_particles[0], particle_test_particles[1], sizeof(Particle) * oms_min(walking, standing));
        }
    }
    TEST_TRUE(count_max < 1200);
}

// The attacks around the figure reach all directions at the same time, their lights are also on all sides
static void test_particle_skill_ring() {
    static CONSTEXPR byte SHAPES[] = { PARTICLE_SHAPE_RING_ATTACKS, PARTICLE_SHAPE_GROUND_RING };
    static CONSTEXPR byte SKILLS[] = { PARTICLE_SKILL_FLAME_PILLAR, PARTICLE_SKILL_CONSECRATION, PARTICLE_SKILL_FROST_NOVA };
    for (int32 test = 0; test < (int32) (ARRAY_COUNT(SHAPES) * ARRAY_COUNT(SKILLS)); ++test) {
        ParticleEffect effect = {};
        effect.start = 1234.5;
        effect.strength = 1.0f;
        effect.kind = PARTICLE_SKILL;
        effect.variant = SKILLS[test / (int32) ARRAY_COUNT(SHAPES)];
        effect.shape = SHAPES[test % (int32) ARRAY_COUNT(SHAPES)];
        effect.distance = 8.0f;
        effect.parts = 8;

        // Farthest particle in the direction of every attack before the first one hits
        ParticleEmitter emitter;
        for (int32 step = 0; step < 4; ++step) {
            const f64 age = 0.9 + 0.1 * (f64) step;
            TEST_TRUE(particle_effect_emitter(&effect, effect.start + age, &emitter));
            const int32 count = particle_emitter_particles(
                &emitter, emitter.position, effect.start + age, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
            );
            f32 farthest[8] = {};
            for (int32 i = 0; i < count; ++i) {
                const f32* const position = particle_test_particles[0][i].position;
                const f32 yaw = atan2f(position[0], position[2]) / OMS_TWO_PI_F32 * 8.0f;
                const int32 sector = ((int32) floorf(yaw + 0.5f) + 8) % 8;
                farthest[sector] = oms_max(farthest[sector], sqrtf(position[0] * position[0] + position[2] * position[2]));
            }
            f32 first = 1000.0f;
            f32 last = 0.0f;
            for (int32 i = 0; i < 8; ++i) {
                first = oms_min(first, farthest[i]);
                last = oms_max(last, farthest[i]);
            }
            TEST_TRUE(first > 1.0f);
            TEST_TRUE(last - first < 1.0f);

            // The lights balance each other
            EmitterLight lights[PARTICLE_EMITTER_LIGHTS_MAX];
            const int32 light_count = particle_spell_lights(&emitter, emitter.position, effect.start + age, lights);
            f32 sum[2] = {};
            for (int32 i = 0; i < light_count; ++i) {
                sum[0] += lights[i].position[0];
                sum[1] += lights[i].position[2];
            }
            TEST_TRUE(light_count == 8);
            TEST_TRUE(fabsf(sum[0]) < 0.01f && fabsf(sum[1]) < 0.01f);
        }
    }
}

// A ground warning has the pattern + the hit of its element, it keeps the element if its area changes
static void test_particle_warning_affinities() {
    int32 count_max = 0;
    for (int32 variant = 0; variant < PARTICLE_WARNING_COUNT; ++variant) {
        for (int32 affinity = 0; affinity < PARTICLE_AFFINITY_COUNT; ++affinity) {
            ParticleEffect effect = {};
            effect.start = 10.0;
            effect.kind = PARTICLE_WARNING;
            effect.variant = (byte) variant;
            effect.affinity = (byte) affinity;
            effect.strength = 1.0f;

            ParticleEmitter emitter;
            TEST_TRUE(particle_effect_emitter(&effect, 10.5, &emitter));
            TEST_TRUE(emitter.state.glow && emitter.state.affinity == affinity && emitter.state.variant == variant);
            TEST_EQUALS(
                emitter.state.color_start,
                affinity ? PARTICLE_AFFINITY_LOOKS[affinity].color_start : PARTICLE_DEFAULTS[PARTICLE_WARNING].color_start
            );

            const f32 camera[3] = { 0.0f, 5.0f, -5.0f };
            const f32 radius = particle_emitter_radius(&emitter);
            bool is_valid = true;
            for (int32 step = 1; step < 24; ++step) {
                const int32 count = particle_spell_particles(&emitter, camera, effect.start + 0.1 * step, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX);
                const uint32 flags = (uint32) particle_test_particles[0][0].params[1];
                is_valid &= count > 0 && ((flags >> 14) & 31U) == (uint32) (PARTICLE_SPRITE_WARNING_CIRCLE + variant)
                    && flags / PARTICLE_FLAG_STYLE == (uint32) affinity;

                // Only the area is visible until it is full
                is_valid &= step >= 18 || count == 1;
                is_valid &= step != 20 || count > 10;
                for (int32 i = 0; i < count; ++i) {
                    const f32* const position = particle_test_particles[0][i].position;
                    is_valid &= sqrtf(position[0] * position[0] + position[1] * position[1] + position[2] * position[2]) <= radius;
                }
                count_max = oms_max(count_max, count);
            }
            TEST_TRUE(is_valid);
        }
    }
    TEST_TRUE(count_max < 600);
}

static void test_particle_skill_affinities() {
    int32 count_max = 0;
    for (int32 skill = 0; skill < PARTICLE_SKILL_COUNT; ++skill) {
        for (int32 affinity = 1; affinity < PARTICLE_AFFINITY_COUNT; ++affinity) {
            // All own effects, the shapes only depend on the element + a few properties of the skill
            for (int32 shape = 0; shape < (skill % 12 ? 1 : (int32) PARTICLE_SHAPE_COUNT); ++shape) {
                ParticleEffect effect = {};
                effect.start = 1234.5;
                effect.strength = 1.0f;
                effect.kind = PARTICLE_SKILL;
                effect.variant = (byte) skill;
                effect.shape = (byte) shape;
                effect.affinity = (byte) affinity;

                ParticleEmitter emitter;
                TEST_TRUE(particle_effect_emitter(&effect, effect.start + 0.1, &emitter));
                TEST_EQUALS(emitter.state.color_start, PARTICLE_AFFINITY_LOOKS[affinity].color_start);
                const f64 life = (f64) emitter.state.life;
                const f32 radius = particle_emitter_radius(&emitter);

                int32 most = 0;
                bool is_valid = true;
                for (f64 age = 0.1; age < 0.85 * life; age += 0.3) {
                    is_valid &= particle_effect_emitter(&effect, effect.start + age, &emitter);
                    const int32 count = particle_emitter_particles(
                        &emitter, emitter.position, effect.start + age, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
                    );
                    most = oms_max(most, count);
                    for (int32 i = 0; i < count; ++i) {
                        const Particle* const particle = &particle_test_particles[0][i];
                        const f32 distance = sqrtf(
                            particle->position[0] * particle->position[0] + particle->position[1] * particle->position[1]
                                + particle->position[2] * particle->position[2]
                        );
                        is_valid &= distance <= radius && particle->position[3] > 0.0f
                            && particle->color[0] >= 0.0f && particle->color[1] >= 0.0f && particle->color[2] >= 0.0f;
                    }
                }
                TEST_TRUE(is_valid);
                TEST_TRUE(most > 10);
                count_max = oms_max(count_max, most);
            }
        }
    }
    TEST_TRUE(count_max < 1800);
}

// The trail stays where the figure was, nothing is left behind while it stands still
static void test_particle_skill_trail() {
    ParticleEmitter emitter = particle_test_emitter(PARTICLE_SKILL);
    particle_emitter_state_shape_set(&emitter.state, PARTICLE_SHAPE_TRAIL);
    emitter.state.is_attached = 1;

    static ParticleTracks tracks;
    f32 position[3] = {};
    f64 time = 100.0;
    for (int32 frame = 0; frame < 300; ++frame) {
        time += 0.01;
        position[0] += 0.03f;
        emitter.track = particle_tracks_update(&tracks, 3, time, position);
    }
    memcpy(emitter.position, position, sizeof(position));

    int32 count = particle_emitter_particles(&emitter, position, time, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX);
    const f32 radius = particle_emitter_radius(&emitter);
    f32 min = position[0];
    f32 max = 0.0f;
    bool is_inside = true;
    for (int32 i = 0; i < count; ++i) {
        min = oms_min(min, particle_test_particles[0][i].position[0]);
        max = oms_max(max, particle_test_particles[0][i].position[0]);
        is_inside &= position[0] - particle_test_particles[0][i].position[0] <= radius;
    }
    TEST_TRUE(count > 50);
    TEST_TRUE(is_inside);
    TEST_TRUE(min < position[0] - 4.0f && max < position[0] + 1.5f);

    for (int32 frame = 0; frame < 300; ++frame) {
        time += 0.01;
        emitter.track = particle_tracks_update(&tracks, 3, time, position);
    }
    count = particle_emitter_particles(&emitter, position, time, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX);
    TEST_EQUALS(count, 0);
}

// Rotation + progress of the shapes in a plane share one value
static void test_particle_plane_pack() {
    for (int32 i = 0; i < 100; ++i) {
        const f32 rotation = -10.0f + 0.2f * (f32) i;
        const f32 progress = 0.01f * (f32) i;
        const f32 value = particle_plane_pack(rotation, progress);
        const f32 back = floorf(value) / (PARTICLE_PLANE_STEPS - 1.0f) * OMS_TWO_PI_F32;
        TEST_EQUALS_WITH_DELTA(value - floorf(value), progress, 0.002f);
        TEST_EQUALS_WITH_DELTA(cosf(back), cosf(rotation), 0.003f);
        TEST_EQUALS_WITH_DELTA(sinf(back), sinf(rotation), 0.003f);
    }
    TEST_EQUALS_WITH_DELTA(particle_plane_pack(0.0f, 1.0f), 0.999f, 0.0001f);
}

// The track returns the position of the time, a teleport doesn't leave particles between the two places
static void test_particle_track() {
    static ParticleTracks tracks;
    memset(&tracks, 0, sizeof(tracks));
    const f64 frame = 1.0 / 60.0;
    f64 time = 5000.0;
    const ParticleTrack* track = NULL;
    for (int32 i = 0; i <= 600; ++i) {
        const f32 position[3] = { (f32) i / 60.0f * 2.0f, 1.0f, 0.0f };
        time = 5000.0 + (f64) i * frame;
        track = particle_tracks_update(&tracks, 7, time, position);
    }

    f32 position[3];
    for (f64 age = 0.0; age < 2.2; age += 0.07) {
        particle_track_at(track, time - age, position);
        TEST_EQUALS_WITH_DELTA(position[0], 20.0f - 2.0f * (f32) age, 0.05f);
        TEST_EQUALS_WITH_DELTA(position[1], 1.0f, 0.001f);
    }

    // Loose particles of a moving emitter stay behind it, an aura moves along as a whole (test_particle_skill_aura)
    ParticleEmitter emitter = particle_test_emitter(PARTICLE_STATUS);
    emitter.rotation[1] = 0.0f;
    emitter.rotation[3] = 1.0f;
    emitter.scale = 1.0f;
    emitter.position[0] = 20.0f;
    emitter.position[1] = 1.0f;
    emitter.position[2] = 0.0f;
    emitter.track = track;
    const int32 count = particle_emitter_particles(&emitter, emitter.position, time, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX);
    const f32 radius = particle_emitter_radius(&emitter);
    f32 behind = 0.0f;
    bool is_valid = count > 4;
    for (int32 i = 0; i < count; ++i) {
        const f32 x = particle_test_particles[0][i].position[0] - 20.0f;
        behind = oms_min(behind, x);
        is_valid &= x < 1.2f && fabsf(x) < radius;
    }
    TEST_TRUE(is_valid);
    TEST_TRUE(behind < -1.0f);

    // Teleport
    const f32 target[3] = { 100.0f, 1.0f, 0.0f };
    track = particle_tracks_update(&tracks, 7, time + frame, target);
    particle_track_at(track, time - 1.0, position);
    TEST_EQUALS_WITH_DELTA(position[0], 100.0f, 0.001f);

    // More emitters than tracks: the oldest one is replaced
    for (uint32 i = 0; i < PARTICLE_TRACKS_MAX; ++i) {
        particle_tracks_update(&tracks, 100 + i, time + 1.0 + (f64) i, target);
    }
    TEST_TRUE(tracks.ids[0] == 100 + PARTICLE_TRACKS_MAX - 1 || tracks.ids[0] >= 100);
    for (int32 i = 0; i < PARTICLE_TRACKS_MAX; ++i) {
        TEST_TRUE(tracks.ids[i] >= 100);
    }
}

// A spell that is cast once starts at its time, looks into its direction + ends
static void test_particle_effect_cast() {
    for (int32 kind = PARTICLE_SLASH; kind < PARTICLE_COUNT; ++kind) {
        if (!((PARTICLE_CAST_BITS >> kind) & 1U)) {
            continue;
        }

        ParticleEffect effect = {};
        effect.start = 1234.5;
        effect.strength = 1.0f;
        effect.kind = (byte) kind;
        effect.yaw = 0.5f * OMS_PI_F32;

        ParticleEmitter emitter;
        const f64 life = (f64) PARTICLE_DEFAULTS[kind].life;
        TEST_FALSE(particle_effect_emitter(&effect, effect.start - 0.1, &emitter));
        TEST_FALSE(particle_effect_emitter(&effect, effect.start + life + 0.1, &emitter));

        int32 count_max = 0;
        f32 far_x = 0.0f;
        for (f64 age = 0.01; age < life; age += 0.04) {
            TEST_TRUE(particle_effect_emitter(&effect, effect.start + age, &emitter));
            const int32 count = particle_emitter_particles(
                &emitter, emitter.position, effect.start + age, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
            );
            count_max = oms_max(count_max, count);
            for (int32 i = 0; i < count; ++i) {
                far_x = oms_max(far_x, particle_test_particles[0][i].position[0]);
            }
        }
        TEST_TRUE(count_max > 5);
        TEST_TRUE(kind != PARTICLE_PROJECTILE || far_x > 0.9f * PARTICLE_DEFAULTS[kind].height);
    }
}

// An effect starts at its time, happens once + stays above the ground
static void test_particle_effect() {
    const byte kinds[] = { PARTICLE_SPLASH, PARTICLE_DEBRIS, PARTICLE_EXPLOSION };
    for (int32 i = 0; i < (int32) ARRAY_COUNT(kinds); ++i) {
        ParticleEffects effects = {};
        ParticleEffect effect = {};
        effect.start = 54321.4;
        effect.position[1] = 5.0f;
        effect.strength = 1.0f;
        effect.height = 0.5f;
        effect.color = 0xFF0000;
        effect.kind = kinds[i];
        particle_effect_add(&effects, &effect);
        particle_effects_shift(&effects, 8.0f, -16.0f);

        ParticleEmitter emitter;
        TEST_FALSE(particle_effect_emitter(&effects.effects[1], 54321.5, &emitter));
        TEST_FALSE(particle_effect_emitter(&effects.effects[0], 54321.3, &emitter));
        TEST_FALSE(particle_effect_emitter(&effects.effects[0], 54340.0, &emitter));
        TEST_TRUE(particle_effect_emitter(&effects.effects[0], 54321.5, &emitter));
        TEST_EQUALS_WITH_DELTA(emitter.position[0], -8.0f, 0.001f);
        TEST_EQUALS_WITH_DELTA(emitter.position[2], 16.0f, 0.001f);

        bool is_valid = true;
        int32 count_max = 0;
        for (f64 age = 0.02; age < 10.0; age += 0.05) {
            if (!particle_effect_emitter(&effects.effects[0], effect.start + age, &emitter)) {
                continue;
            }

            const int32 count = particle_emitter_particles(
                &emitter, emitter.position, effect.start + age, particle_test_particles[0], PARTICLE_EMITTER_PARTICLES_MAX
            );
            count_max = oms_max(count_max, count);
            for (int32 k = 0; k < count; ++k) {
                is_valid &= particle_test_particles[0][k].position[1] >= emitter.position[1];
            }
        }
        TEST_TRUE(is_valid);
        TEST_TRUE(count_max > 10 && count_max < 400);

        // The list is a ring
        for (int32 k = 0; k < PARTICLE_EFFECTS_MAX; ++k) {
            effect.start += 1.0;
            particle_effect_add(&effects, &effect);
        }
        TEST_EQUALS(effects.next, 1);
        TEST_TRUE(effects.effects[0].start > effects.effects[1].start);
    }
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main ParticleEmitterTest
#endif

int main() {
    TEST_INIT(1000);

    TEST_RUN(test_particle_emitter_particles);
    TEST_RUN(test_particle_emitter_hail_storm);
    TEST_RUN(test_particle_emitter_fog);
    TEST_RUN(test_particle_emitter_weather);
    TEST_RUN(test_particle_emitter_box);
    TEST_RUN(test_particle_emitter_per_area);
    TEST_RUN(test_particle_emitter_limit);
    TEST_RUN(test_particle_emitter_lights);
    TEST_RUN(test_particle_emitter_lights_move);
    TEST_RUN(test_particle_spell_scenery_light);
    TEST_RUN(test_particle_emitter_fade);
    TEST_RUN(test_particle_emitter_bubbles);
    TEST_RUN(test_particle_emitter_leaves);
    TEST_RUN(test_particles_sort);
    TEST_RUN(test_particle_emitter_footsteps);
    TEST_RUN(test_particle_emitter_groups);
    TEST_RUN(test_particle_emitter_animals);
    TEST_RUN(test_particle_emitter_portal);
    TEST_RUN(test_particle_effect);
    TEST_RUN(test_particle_effect_cast);
    TEST_RUN(test_particle_spell_variants);
    TEST_RUN(test_particle_skills);
    TEST_RUN(test_particle_skill_shapes);
    TEST_RUN(test_particle_skill_size);
    TEST_RUN(test_particle_skill_affinities);
    TEST_RUN(test_particle_warning_affinities);
    TEST_RUN(test_particle_skill_aura);
    TEST_RUN(test_particle_skill_ring);
    TEST_RUN(test_particle_skill_trail);
    TEST_RUN(test_particle_plane_pack);
    TEST_RUN(test_particle_track);

    TEST_FINALIZE();

    return 0;
}
