#include "../TestFramework.h"
#include "../../environment/Weather.h"

/**
 * Tests for the weather of the map quadrants
 */

static void test_weather_quadrant() {
    static Weather weather;
    ZERO_PTR(&weather);
    weather.current[WEATHER_RAIN] = 0.5f;
    weather.current[WEATHER_TORNADO] = 1.0f;
    weather.wind_x = -0.5f * WEATHER_WIND_SPEED_MAX;
    weather.tornado.active = true;
    weather.tornado.x = 10.0f;
    weather.tornado.z = -0.5f;

    // The tornado is only in the quadrant of its base
    WeatherQuadrant quadrant;
    weather_quadrant(&weather, 10.0f, -10.0f, VOXEL_LIQUID_WATER, &quadrant);
    TEST_EQUALS_WITH_DELTA(quadrant.strength[WEATHER_RAIN], 0.5f, 0.001f);
    TEST_EQUALS_WITH_DELTA(quadrant.strength[WEATHER_TORNADO], 1.0f, 0.001f);
    TEST_EQUALS_WITH_DELTA(quadrant.wind_x, -0.5f * WEATHER_WIND_SPEED_MAX, 0.001f);
    TEST_EQUALS_WITH_DELTA(quadrant.wave_strength, 0.5f, 0.001f);

    weather_quadrant(&weather, 0.0f, -10.0f, VOXEL_LIQUID_NONE, &quadrant);
    TEST_EQUALS_WITH_DELTA(quadrant.strength[WEATHER_RAIN], 0.5f, 0.001f);
    TEST_EQUALS_WITH_DELTA(quadrant.strength[WEATHER_TORNADO], 0.0f, 0.001f);
    TEST_EQUALS_WITH_DELTA(quadrant.wave_strength, 0.0f, 0.001f);

    // Stronger than the wind slider (storm), no waves on ice
    weather.wind_x = 3.0f * WEATHER_WIND_SPEED_MAX;
    weather_quadrant(&weather, 0.0f, 0.0f, VOXEL_LIQUID_WATER, &quadrant);
    TEST_EQUALS_WITH_DELTA(quadrant.wave_strength, 1.0f, 0.001f);
    weather_quadrant(&weather, 0.0f, 0.0f, VOXEL_LIQUID_ICE, &quadrant);
    TEST_EQUALS_WITH_DELTA(quadrant.wave_strength, 0.0f, 0.001f);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main EnvironmentWeatherTest
#endif

int main() {
    TEST_INIT(20);

    TEST_RUN(test_weather_quadrant);

    TEST_FINALIZE();

    return 0;
}
