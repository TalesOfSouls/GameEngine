#include "../TestFramework.h"
#include "../../physics/Chain.h"

/**
 * Tests for the hanging parts of objects
 */

static Chain chain_test_create(int32 links) {
    Chain chain = {};
    chain.id = 7;
    chain.pivot = { 10.0f, 5.0f, -3.0f };
    chain.down = { 0.0f, -1.0f, 0.0f };
    chain.links = links;
    chain.link_length = links ? 0.1f : 0.0f;
    chain.body_length = 0.3f;
    chain.weight = 1.0f;
    chain.drag = 1.0f;
    chain.wind = 1.0f;
    chain.angle = 1.0f;

    return chain;
}

// Largest horizontal distance of the weight to the pivot
static f32 chain_test_run(ChainSimulation* simulation, const Chain* chain, f32 wind, f64 from, f64 to) {
    const f32 weather[2] = { wind, 0.0f };
    f32 distance = 0.0f;
    for (f64 now = from; now < to; now += 1.0 / 60.0) {
        chain_update(simulation, chain, weather, now);
        const v3_f32 end = simulation->position[chain->links + 1];
        distance = oms_max(distance, hypotf(end.x, end.z));
    }

    return distance;
}

static void test_chain_rest() {
    const Chain chain = chain_test_create(4);
    ChainSimulation simulation = {};
    TEST_EQUALS_WITH_DELTA(chain_test_run(&simulation, &chain, 0.0f, 1.0, 5.0), 0.0f, 0.001f);
    TEST_EQUALS_WITH_DELTA(simulation.position[5].y, -0.7f, 0.001f);
}

static void test_chain_wind() {
    Chain chain = chain_test_create(4);
    ChainSimulation simulation = {};
    const f32 light = chain_test_run(&simulation, &chain, 6.0f, 1.0, 9.0);
    TEST_TRUE(light > 0.05f);

    // A heavy or protected part + a smaller area move less
    simulation = {};
    chain.weight = 10.0f;
    const f32 heavy = chain_test_run(&simulation, &chain, 6.0f, 1.0, 9.0);
    TEST_TRUE(heavy < light * 0.5f);

    simulation = {};
    chain.weight = 1.0f;
    chain.drag = 0.1f;
    TEST_TRUE(chain_test_run(&simulation, &chain, 6.0f, 1.0, 9.0) < light * 0.5f);

    simulation = {};
    chain.wind = 0.0f;
    TEST_EQUALS_WITH_DELTA(chain_test_run(&simulation, &chain, 6.0f, 1.0, 9.0), 0.0f, 0.001f);
}

static void test_chain_limits() {
    // A storm: no segment is stretched, turned too far or leaves the plane of the hinge
    Chain chain = chain_test_create(3);
    chain.angle = 0.5f;
    chain.axis = { 1.0f, 0.0f, 0.0f };
    ChainSimulation simulation = {};
    const f32 weather[2] = { 20.0f, 60.0f };
    bool is_valid = true;
    for (int32 i = 0; i < 600; ++i) {
        chain_update(&simulation, &chain, weather, 1.0 + i / 60.0);
        for (int32 j = 0; j < 4; ++j) {
            const v3_f32 a = simulation.position[j];
            const v3_f32 b = simulation.position[j + 1];
            const v3_f32 d = { b.x - a.x, b.y - a.y, b.z - a.z };
            const f32 length = sqrtf(vec3_dot(d, d));
            is_valid = is_valid
                && fabsf(length - chain_segment_length(&chain, j)) < 0.001f
                && fabsf(d.x) < 0.001f
                && -d.y / length > cosf(0.5f) - 0.001f;
        }
    }
    TEST_TRUE(is_valid);
}

static void test_chain_pendulum() {
    // The object is moved: the part swings with the period of a pendulum + comes to rest
    Chain chain = chain_test_create(0);
    chain.body_length = 1.0f;
    ChainSimulation simulation = {};
    const f32 weather[2] = {};
    chain_update(&simulation, &chain, weather, 1.0);
    chain.pivot.x += 0.1f;

    f64 first = 0.0;
    f64 last = 0.0;
    int32 crossings = 0;
    f32 before = -0.1f;
    for (f64 now = 1.0; now < 11.0; now += 1.0 / 120.0) {
        chain_update(&simulation, &chain, weather, now);
        const f32 x = simulation.position[1].x;
        if (before < 0.0f && x >= 0.0f) {
            first = crossings ? first : now;
            last = now;
            ++crossings;
        }
        before = x;
    }
    TEST_TRUE(crossings > 3);
    TEST_EQUALS_WITH_DELTA((f32) ((last - first) / (crossings - 1)), 2.006f, 0.05f);
    TEST_TRUE(chain_test_run(&simulation, &chain, 0.0f, 30.0, 60.0) < 0.05f);
}

static void test_chain_both_ends() {
    // Level, inclined, almost straight + with a lot of slack
    const v3_f32 ends[] = { { 0.9f, 0.0f, 0.0f }, { 0.6f, 0.4f, 0.3f }, { 1.17f, 0.0f, 0.0f }, { 0.2f, 0.0f, 0.0f } };
    for (int32 i = 0; i < (int32) ARRAY_COUNT(ends); ++i) {
        Chain chain = chain_test_create(11);
        chain.body_length = chain.link_length;
        chain.has_end = true;
        chain.end = ends[i];

        // Height of the maps: an f32 is too coarse for the way of a step there
        chain.pivot.y = 4102.25f;

        // Rest position: below the ends + the length of the segments is (almost) correct
        v3_f32 nodes[CHAIN_NODES_MAX];
        chain_rest(&chain, nodes);
        TEST_TRUE(nodes[6].y < 0.5f * chain.end.y);
        f32 error = 0.0f;
        for (int32 j = 0; j < 12; ++j) {
            const v3_f32 d = { nodes[j + 1].x - nodes[j].x, nodes[j + 1].y - nodes[j].y, nodes[j + 1].z - nodes[j].z };
            error = oms_max(error, fabsf(sqrtf(vec3_dot(d, d)) - 0.1f));
        }
        TEST_TRUE(error < (i == 3 ? 0.03f : 0.005f));

        // Without wind the simulation stays there, a storm doesn't tear it apart
        ChainSimulation simulation = {};
        chain_test_run(&simulation, &chain, 0.0f, 1.0, 5.0);
        error = 0.0f;
        for (int32 j = 0; j < 13; ++j) {
            error = oms_max(error, fabsf(simulation.position[j].y - nodes[j].y));
            error = oms_max(error, fabsf(simulation.position[j].x - nodes[j].x));
        }
        TEST_TRUE(error < (i == 3 ? 0.04f : 0.01f));

        const f32 before = simulation.position[6].z;
        const f32 storm[2] = { 5.0f, 30.0f };
        f32 stretch = 0.0f;
        for (f64 now = 5.0; now < 10.0; now += 1.0 / 60.0) {
            chain_update(&simulation, &chain, storm, now);
            for (int32 j = 0; j < 12; ++j) {
                const v3_f32 a = simulation.position[j];
                const v3_f32 b = simulation.position[j + 1];
                const v3_f32 d = { b.x - a.x, b.y - a.y, b.z - a.z };
                stretch = oms_max(stretch, sqrtf(vec3_dot(d, d)) / 0.1f);
            }
        }
        TEST_TRUE(stretch < 1.02f);
        TEST_TRUE(simulation.position[6].z > before + 0.02f);
        TEST_EQUALS(simulation.position[12].x, chain.end.x);
        TEST_EQUALS(simulation.position[12].y, chain.end.y);
    }
}

static void test_chain_heavy_weight() {
    // A long chain on a map (large coordinates): the wind hardly moves a heavy weight, it doesn't wobble at the end of the chain
    Chain chain = chain_test_create(12);
    chain.pivot = { -412.125f, 4102.25f, 14.75f };
    chain.link_length = 0.25f;
    chain.weight = 10.0f;
    ChainSimulation simulation = {};
    const f32 weather[2] = { 0.0f, 7.0f };
    f32 angle = 0.0f;
    for (f64 now = 100.0; now < 120.0; now += 1.0 / 60.0) {
        chain_update(&simulation, &chain, weather, now);
        const v3_f32 a = chain_node(&simulation, 12);
        const v3_f32 b = chain_node(&simulation, 13);
        angle = oms_max(angle, atan2f(hypotf(b.x - a.x, b.z - a.z), a.y - b.y));
    }
    TEST_TRUE(angle > 0.02f);
    TEST_TRUE(angle < 0.2f);
}

static void test_chain_find() {
    ChainSimulation simulations[2] = {};
    simulations[0].id = 1;
    simulations[0].time = 5.0;
    simulations[1].id = 2;
    simulations[1].time = 4.0;
    TEST_TRUE(chain_simulation_find(simulations, 2, 1, 5.0) == &simulations[0]);
    TEST_TRUE(chain_simulation_find(simulations, 2, 3, 5.0) == &simulations[1]);
    simulations[1].time = 5.0;
    TEST_TRUE(chain_simulation_find(simulations, 2, 3, 5.0) == NULL);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main PhysicsChainTest
#endif

int main() {
    TEST_INIT(100);

    TEST_RUN(test_chain_rest);
    TEST_RUN(test_chain_both_ends);
    TEST_RUN(test_chain_heavy_weight);
    TEST_RUN(test_chain_wind);
    TEST_RUN(test_chain_limits);
    TEST_RUN(test_chain_pendulum);
    TEST_RUN(test_chain_find);

    TEST_FINALIZE();

    return 0;
}
