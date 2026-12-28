#include "../TestFramework.h"

// Usually defined by the application (config.h), the mixer needs it
#ifndef AUDIO_CHANNELS
    #define AUDIO_CHANNELS 2
#endif

#include "../../memory/BufferMemory.cpp"
#include "../../memory/ChunkMemoryT.cpp"
#include "../../audio/AudioCommandProducer.h"
#include "../../audio/AudioCommandConsumer.h"
#include "../../audio/SoundSetParser.h"
#include "../../audio/Audio.cpp"

/**
 * Tests for audio/AudioCommandProducer.h and audio/AudioCommandConsumer.h
 *
 * The thread pool has a queue but no workers, a started load therefore stays in the queue. That way the tests decide
 * when the pool is full. All tests are single threaded.
 */

#define TEST_AUDIO_COMMANDS 8
#define TEST_AUDIO_INSTANCES 4
#define TEST_AUDIO_POOL_JOBS 2
#define TEST_AUDIO_SOUND_SETS 2
#define TEST_AUDIO_EMITTERS 2

struct AudioCommandTestSetup {
    BufferMemory mem;
    AssetArchive archive;
    AssetManagementSystem ams;
    ThreadPool pool;
    AudioMixer mixers[2];
    AudioCommandBuffer commands;
    AudioSoundSet sound_sets[TEST_AUDIO_SOUND_SETS];
    AudioEmitter emitters[TEST_AUDIO_EMITTERS];
};

static AudioCommandTestSetup _audio_command_test;

static AudioCommandTestSetup* audio_command_test_create() {
    AudioCommandTestSetup* const test = &_audio_command_test;
    memset((void *) test, 0, sizeof(*test));

    buffer_alloc(&test->mem, 1 * MEGABYTE, 1 * MEGABYTE);
    ams_create(&test->ams, &test->mem, 0, 8);
    queue_init(&test->pool.work_queue, &test->mem, TEST_AUDIO_POOL_JOBS, 64);

    for (int32 i = 0; i < ARRAY_COUNT(test->mixers); ++i) {
        chunk_init(&test->mixers[i].audio_instances, &test->mem, TEST_AUDIO_INSTANCES, 64);
    }

    queue_init(&test->commands.queue, &test->mem, TEST_AUDIO_COMMANDS, 64);
    test->commands.mixers = test->mixers;
    test->commands.mixer_count = ARRAY_COUNT(test->mixers);
    test->commands.asset_archives = &test->archive;
    test->commands.ams = &test->ams;
    test->commands.thread_pool = &test->pool;
    test->commands.sound_sets = test->sound_sets;
    test->commands.sound_set_count = TEST_AUDIO_SOUND_SETS;
    test->commands.emitters = test->emitters;
    test->commands.emitter_count = TEST_AUDIO_EMITTERS;
    test->commands.rng = 1234;

    return test;
}

static void audio_command_test_free(AudioCommandTestSetup* const test) {
    buffer_free(&test->mem);
}

static int32 audio_command_test_count(AudioMixer* const mixer) {
    int32 count = 0;
    for (int32 i = 0; i < mixer->audio_instances.capacity; ++i) {
        count += ((AudioInstance *) chunk_element_get(&mixer->audio_instances, i))->id != 0;
    }

    return count;
}

static AudioInstance* audio_command_test_find(AudioMixer* const mixer, int32 id) {
    for (int32 i = 0; i < mixer->audio_instances.capacity; ++i) {
        AudioInstance* const instance = (AudioInstance *) chunk_element_get(&mixer->audio_instances, i);
        if (instance->id == id) {
            return instance;
        }
    }

    return NULL;
}

static void test_audio_command_queue_full() {
    AudioCommandTestSetup* const test = audio_command_test_create();

    // The queue holds one element less than its capacity
    for (int32 i = 0; i < TEST_AUDIO_COMMANDS - 1; ++i) {
        TEST_TRUE(thrd_cmd_audio_stop(&test->commands, 0, 1));
    }

    TEST_FALSE(thrd_cmd_audio_stop(&test->commands, 0, 1));
    TEST_FALSE(thrd_cmd_audio_play(&test->commands, 5));
    TEST_FALSE(thrd_cmd_audio_effect(&test->commands, 0, 1, 1));

    audio_commands_execute(&test->commands);
    TEST_TRUE(queue_is_empty(&test->commands.queue));
    TEST_TRUE(thrd_cmd_audio_stop(&test->commands, 0, 1));

    audio_command_test_free(test);
}

static void test_audio_command_order() {
    AudioCommandTestSetup* const test = audio_command_test_create();

    // The pool is full, removed instances are released immediately (no load is running)
    thread_pool_add_work_start(&test->pool);
    thread_pool_add_work_start(&test->pool);

    // More rounds than the capacity of the queue -> it wraps around
    int32 wrong = 0;
    for (int32 i = 0; i < 3 * TEST_AUDIO_COMMANDS; ++i) {
        thrd_cmd_audio_play(&test->commands, 5, 0, 0, 1.0f, 7);
        thrd_cmd_audio_effect(&test->commands, 0, 7, 1);
        thrd_cmd_audio_effect(&test->commands, 0, 7, 2);
        audio_commands_execute(&test->commands);

        const AudioInstance* const instance = audio_command_test_find(&test->mixers[0], 7);
        wrong += !instance || instance->effect != 2;

        thrd_cmd_audio_play(&test->commands, 5, 0, 0, 1.0f, 8);
        thrd_cmd_audio_stop(&test->commands, 0, 7);
        thrd_cmd_audio_stop(&test->commands, 0, 8);
        audio_commands_execute(&test->commands);

        wrong += audio_command_test_count(&test->mixers[0]) != 0;
    }

    TEST_EQUALS(wrong, 0);

    audio_command_test_free(test);
}

static void test_audio_command_play() {
    AudioCommandTestSetup* const test = audio_command_test_create();

    thrd_cmd_audio_play(&test->commands, 5, 1, 4, 0.5f);
    audio_commands_execute(&test->commands);

    // Only the requested mixer, the default id is the asset id + 1
    TEST_EQUALS(audio_command_test_count(&test->mixers[0]), 0);
    TEST_EQUALS(audio_command_test_count(&test->mixers[1]), 1);

    const AudioInstance* const instance = audio_command_test_find(&test->mixers[1], 6);
    TEST_NOT_EQUALS(instance, NULL);
    TEST_EQUALS(instance->state, (int32) AUDIO_INSTANCE_STATE_LOADING);
    TEST_EQUALS(instance->effect, 4);
    TEST_TRUE(instance->volume == 0.5f);
    TEST_EQUALS(instance->load.state, (uint32) ASSET_AUDIO_LOAD_RUNNING);

    // The load is the only job of the pool
    ThreadPoolJob job = {};
    TEST_TRUE(queue_dequeue(&test->pool.work_queue, &job));
    TEST_EQUALS(job.arg, (void *) &instance->load);
    TEST_FALSE(queue_dequeue(&test->pool.work_queue, &job));

    audio_command_test_free(test);
}

static void test_audio_command_replace() {
    AudioCommandTestSetup* const test = audio_command_test_create();
    thread_pool_add_work_start(&test->pool);
    thread_pool_add_work_start(&test->pool);

    thrd_cmd_audio_play(&test->commands, 5, 0, 0, 1.0f, 7);
    thrd_cmd_audio_play(&test->commands, 5, 0, 0, 1.0f, 7);
    audio_commands_execute(&test->commands);
    TEST_EQUALS(audio_command_test_count(&test->mixers[0]), 2);

    thrd_cmd_audio_play(&test->commands, 5, 0, 0, 1.0f, 7, true);
    audio_commands_execute(&test->commands);
    TEST_EQUALS(audio_command_test_count(&test->mixers[0]), 1);

    audio_command_test_free(test);
}

static void test_audio_command_pool_full() {
    AudioCommandTestSetup* const test = audio_command_test_create();

    ThreadPoolJob* const blocker = thread_pool_add_work_start(&test->pool);
    TEST_NOT_EQUALS(blocker, NULL);
    TEST_NOT_EQUALS(thread_pool_add_work_start(&test->pool), NULL);
    TEST_EQUALS(thread_pool_add_work_start(&test->pool), NULL);

    thrd_cmd_audio_play(&test->commands, 5);
    thrd_cmd_audio_play(&test->commands, 9, 1);
    audio_commands_execute(&test->commands);

    // The sounds wait in the mixer, they don't block the queue
    TEST_TRUE(queue_is_empty(&test->commands.queue));
    AudioInstance* const instance = audio_command_test_find(&test->mixers[0], 6);
    TEST_NOT_EQUALS(instance, NULL);
    TEST_EQUALS(instance->load.state, (uint32) ASSET_AUDIO_LOAD_NONE);

    // A mix keeps the waiting instance
    audio_mixer_instance_load_update(&test->mixers[0], instance, 0);
    TEST_EQUALS(instance->id, 6);
    TEST_EQUALS(instance->state, (int32) AUDIO_INSTANCE_STATE_LOADING);

    // One slot gets free -> only the first load starts
    ThreadPoolJob job = {};
    queue_enqueue_end(&test->pool.work_queue, blocker);
    TEST_TRUE(queue_dequeue(&test->pool.work_queue, &job));
    audio_commands_execute(&test->commands);

    TEST_EQUALS(instance->load.state, (uint32) ASSET_AUDIO_LOAD_RUNNING);
    TEST_EQUALS(instance->load.asset_id, 5);
    TEST_EQUALS(audio_command_test_find(&test->mixers[1], 10)->load.state, (uint32) ASSET_AUDIO_LOAD_NONE);

    audio_command_test_free(test);
}

#define TEST_AUDIO_MIX_FRAMES 480

// First output frame of a constant sound with the start time, all mixes in a row
static int32 audio_start_time_test_frame(uint64 start_time, uint64 effect) {
    AudioCommandTestSetup* const test = audio_command_test_create();
    AudioMixer* const mixer = &test->mixers[0];

    static int16 samples[TEST_AUDIO_MIX_FRAMES * 2];
    static int16 output[TEST_AUDIO_MIX_FRAMES * 2];
    static f32 mix[TEST_AUDIO_MIX_FRAMES * 2];
    for (int32 i = 0; i < ARRAY_COUNT(samples); ++i) {
        samples[i] = 1000;
    }

    mixer->settings.sample_rate = 48000;
    mixer->settings.sample_size = 4;
    mixer->settings.master_volume = 1.0f;
    mixer->settings.buffer = output;
    mixer->buffer_mix = mix;

    Audio audio = {};
    audio.sample_rate = 48000;
    audio.channels = 2;
    audio.size = sizeof(samples);
    audio.data = (byte *) samples;

    AudioInstance settings = {};
    settings.volume = 1.0f;
    settings.effect = effect;
    settings.start_time = start_time;
    audio_mixer_play(mixer, 1, &audio, audio.size, &settings);

    int32 first = -1;
    int32 count = 0;
    for (int32 i = 0; i < 10; ++i) {
        // The device is always 960 frames (20 ms) behind, the first mix is heard at 1.02 s
        audio_mixer_clock_update(mixer, 1 * SEC_MICRO + (uint64) i * 10 * MILLI_MICRO, 960);
        audio_mixer_mix(mixer, TEST_AUDIO_MIX_FRAMES * 4, 8);

        for (int32 j = 0; j < TEST_AUDIO_MIX_FRAMES; ++j) {
            if (output[j * 2]) {
                first = first < 0 ? i * TEST_AUDIO_MIX_FRAMES + j : first;
                ++count;
            }
        }
    }

    // The sound is complete, it doesn't lose the frames before its start
    TEST_EQUALS(count, TEST_AUDIO_MIX_FRAMES);
    TEST_EQUALS(audio_command_test_count(mixer), 0);

    audio_command_test_free(test);

    return first;
}

static void test_audio_start_time() {
    // As soon as possible, already passed, before the first mix
    TEST_EQUALS(audio_start_time_test_frame(0, 0), 0);
    TEST_EQUALS(audio_start_time_test_frame(500 * MILLI_MICRO, 0), 0);
    TEST_EQUALS(audio_start_time_test_frame(1020 * MILLI_MICRO, 0), 0);

    // 48 frames per ms
    TEST_EQUALS(audio_start_time_test_frame(1021 * MILLI_MICRO, 0), 48);
    TEST_EQUALS(audio_start_time_test_frame(1030 * MILLI_MICRO, 0), 480);
    TEST_EQUALS(audio_start_time_test_frame(1053 * MILLI_MICRO, 0), 1584);
    TEST_EQUALS(audio_start_time_test_frame(1053 * MILLI_MICRO, AUDIO_EFFECT_TREMOLO), 1584);
}

static void test_audio_clock() {
    AudioCommandTestSetup* const test = audio_command_test_create();
    AudioMixer* const mixer = &test->mixers[0];
    mixer->settings.sample_rate = 48000;

    // The measured delay jumps by 10 ms (device period), the real one is the average
    for (int32 i = 0; i < 400; ++i) {
        audio_mixer_clock_update(mixer, 1 * SEC_MICRO + (uint64) i * 10 * MILLI_MICRO, (i & 1) ? 1200 : 720);
        mixer->frames_mixed += 480;
    }

    // Frame 0 is heard at 1.02 s
    TEST_TRUE(mixer->clock_origin > 1019800.0 && mixer->clock_origin < 1020200.0);

    // A gap of 500 ms in the output is applied immediately
    audio_mixer_clock_update(mixer, 1 * SEC_MICRO + 4500 * MILLI_MICRO, 960);
    TEST_TRUE(mixer->clock_origin > 1519999.0 && mixer->clock_origin < 1520001.0);

    audio_command_test_free(test);
}

static void test_audio_command_start_time() {
    AudioCommandTestSetup* const test = audio_command_test_create();

    thrd_cmd_audio_play(&test->commands, 5, 0, 0, 1.0f, 7, false, 123456789);
    audio_commands_execute(&test->commands);

    // The asset still has to be loaded, the start time waits with the instance
    TEST_EQUALS(audio_command_test_find(&test->mixers[0], 7)->start_time, 123456789);

    audio_command_test_free(test);
}

static void test_sound_set_parse() {
    static const char text[] =
        "// Birds\r\n"
        "sound_set\r\n"
        "    mode: shuffle   // comment\r\n"
        "    volume: 0.7 1.0\r\n"
        "    pitch: 1.5\r\n"
        "\r\n"
        "    sound: birds/robin.wav weight: 3\r\n"
        "    sound: owl.wav // comment";

    SoundSetSource source;
    SoundSetError error = {};
    TEST_TRUE(sound_set_parse(text, &source, &error));
    TEST_EQUALS(source.set.count, 2);
    TEST_EQUALS(source.path_lengths[0], 15);
    TEST_EQUALS(memcmp(source.paths[0], "birds/robin.wav", 15), 0);
    TEST_EQUALS(source.path_lengths[1], 7);
    TEST_EQUALS(source.sounds[0].weight, 3);
    TEST_EQUALS(source.sounds[1].weight, 1);

    source.sounds[0].asset_id = 0x07000005;
    source.sounds[1].asset_id = 9;

    // Binary format
    byte data[SOUND_SET_HEADER_SIZE + 2 * SOUND_SET_ENTRY_SIZE];
    TEST_EQUALS(sound_set_to_data(&source.set, data), (int32) sizeof(data));

    SoundSetEntry sounds[2];
    SoundSet set = {};
    set.sounds = sounds;
    TEST_TRUE(sound_set_from_data(data, sizeof(data), &set));
    TEST_EQUALS((int32) set.mode, (int32) SOUND_SET_MODE_SHUFFLE);
    TEST_EQUALS(set.count, 2);
    TEST_TRUE(set.volume_min == 0.7f && set.volume_max == 1.0f);
    TEST_TRUE(set.pitch_min == 1.5f && set.pitch_max == 1.5f);
    TEST_EQUALS(set.sounds[0].asset_id, 0x07000005);
    TEST_EQUALS(set.sounds[0].weight, 3);
    TEST_EQUALS(set.sounds[1].asset_id, 9);

    // Damaged data
    TEST_FALSE(sound_set_from_data(data, sizeof(data) - 1, &set));
    TEST_EQUALS(set.count, 0);

    // Errors with their line
    static const struct { const char* text; int32 line; } invalid[] = {
        { "", 1 },
        { "sound_set", 1 },
        { "sound: a.wav", 1 },
        { "sound_set\n mode: other\n sound: a.wav", 2 },
        { "sound_set\n volume: 1.0 0.5\n sound: a.wav", 2 },
        { "sound_set\n volume: 1.5\n sound: a.wav", 2 },
        { "sound_set\n pitch: 0.1 1\n sound: a.wav", 2 },
        { "sound_set\n distance: 5 60\n sound: a.wav", 2 },
        { "sound_set\n\n sound: a.mp3", 3 },
        { "sound_set\n sound: a.wav weight: 0", 2 },
        { "sound_set\n sound: a.wav weight: 1.5", 2 },
        { "sound_set\n sound: a.wav b.wav", 2 },
        { "sound_set\n mode: random shuffle\n sound: a.wav", 2 },
        { "sound_set\n name: birds\n sound: a.wav", 2 },
    };

    for (int32 i = 0; i < ARRAY_COUNT(invalid); ++i) {
        TEST_FALSE(sound_set_parse(invalid[i].text, &source, &error));
        TEST_EQUALS(error.line, invalid[i].line);
        TEST_NOT_EQUALS(error.message, NULL);
    }
}

static void test_sound_set_pick() {
    SoundSetEntry sounds[3] = { { 10, 3 }, { 11, 2 }, { 12, 1 } };
    SoundSet set = {};
    set.sounds = sounds;
    set.count = 3;
    uint32 rng = 1;

    // Shuffle: the weights are exact in every round
    set.mode = SOUND_SET_MODE_SHUFFLE;
    SoundSetPlayState state = {};
    int32 wrong = 0;
    for (int32 round = 0; round < 500; ++round) {
        int32 counts[3] = {};
        for (int32 i = 0; i < 6; ++i) {
            ++counts[sound_set_pick(&set, &state, &rng)];
        }

        wrong += counts[0] != 3 || counts[1] != 2 || counts[2] != 1;
    }
    TEST_EQUALS(wrong, 0);

    // Random: never twice in a row, a higher weight plays more often
    set.mode = SOUND_SET_MODE_RANDOM;
    state = {};
    int32 counts[3] = {};
    int32 last = -1;
    for (int32 i = 0; i < 6000; ++i) {
        const int32 picked = sound_set_pick(&set, &state, &rng);
        wrong += picked == last;
        last = picked;
        ++counts[picked];
    }
    TEST_EQUALS(wrong, 0);
    TEST_TRUE(counts[0] > counts[1] && counts[1] > counts[2] && counts[2] > 600);

    set.mode = SOUND_SET_MODE_SEQUENCE;
    state = {};
    for (int32 i = 0; i < 7; ++i) {
        wrong += sound_set_pick(&set, &state, &rng) != i % 3;
    }
    TEST_EQUALS(wrong, 0);

    // The set lost sounds (asset reload), a single sound repeats
    state.last = 3;
    set.count = 1;
    for (int32 mode = 0; mode < SOUND_SET_MODE_SIZE; ++mode) {
        set.mode = (SoundSetMode) mode;
        TEST_EQUALS(sound_set_pick(&set, &state, &rng), 0);
        TEST_EQUALS(sound_set_pick(&set, &state, &rng), 0);
    }
}

static int16 _audio_mix_test_output[TEST_AUDIO_MIX_FRAMES * 2];
static f32 _audio_mix_test_buffer[TEST_AUDIO_MIX_FRAMES * 2];

static void audio_mix_test_mixer(AudioMixer* const mixer) {
    mixer->settings.sample_rate = 48000;
    mixer->settings.sample_size = 4;
    mixer->settings.master_volume = 1.0f;
    mixer->settings.buffer = _audio_mix_test_output;
    mixer->buffer_mix = _audio_mix_test_buffer;
}

static void test_audio_pitch() {
    static int16 samples[4800];
    for (int32 i = 0; i < ARRAY_COUNT(samples); ++i) {
        samples[i] = (int16) (i * 4);
    }

    Audio audio = {};
    audio.sample_rate = 48000;
    audio.channels = 1;
    audio.size = sizeof(samples);
    audio.data = (byte *) samples;

    // 1.0 uses another path than the other pitches, the reverb the path with effects
    static const struct { f32 pitch; uint64 effect; int32 mixes; } cases[] = {
        { 1.0f, 0, 10 },
        { 2.0f, 0, 5 },
        { 0.5f, 0, 20 },
        { 0.5f, AUDIO_EFFECT_TREMOLO, 20 },
    };

    for (int32 c = 0; c < ARRAY_COUNT(cases); ++c) {
        AudioCommandTestSetup* const test = audio_command_test_create();
        AudioMixer* const mixer = &test->mixers[0];
        audio_mix_test_mixer(mixer);

        AudioInstance settings = {};
        settings.volume = 1.0f;
        settings.pitch = cases[c].pitch;
        settings.effect = cases[c].effect;
        audio_mixer_play(mixer, 1, &audio, audio.size, &settings);

        // The second mix continues exactly where the first one ended
        audio_mixer_mix(mixer, TEST_AUDIO_MIX_FRAMES * 4, 8);
        audio_mixer_mix(mixer, TEST_AUDIO_MIX_FRAMES * 4, 8);
        if (!cases[c].effect) {
            TEST_EQUALS((int32) _audio_mix_test_output[0], (int32) (480 * 4 * cases[c].pitch));
            TEST_EQUALS((int32) _audio_mix_test_output[2 * 101], (int32) (581 * 4 * cases[c].pitch));
            TEST_EQUALS((int32) _audio_mix_test_output[2 * 101 + 1], (int32) (581 * 4 * cases[c].pitch));
        }

        int32 mixes = 2;
        for (; audio_command_test_count(mixer) && mixes < 100; ++mixes) {
            audio_mixer_mix(mixer, TEST_AUDIO_MIX_FRAMES * 4, 8);
        }

        // The end is found by the mix after the last frame
        TEST_EQUALS(mixes, cases[c].mixes + 1);

        audio_command_test_free(test);
    }
}

static void test_audio_position() {
    static int16 samples[48000];
    for (int32 i = 0; i < ARRAY_COUNT(samples); ++i) {
        samples[i] = 10000;
    }

    Audio audio = {};
    audio.sample_rate = 48000;
    audio.channels = 1;
    audio.size = sizeof(samples);
    audio.data = (byte *) samples;

    static const struct { f32 x; f32 z; int32 left; int32 right; } cases[] = {
        // Inside of the minimum distance in front of the listener, straight ahead, out of range
        { 0.0f, 0.0f, 10000, 10000 },
        { 0.0f, -2.0f, 10000, 10000 },
        { 0.0f, -6.0f, 2500, 2500 },
        { 0.0f, 10.0f, 0, 0 },

        // Side: the other ear only hears 15 %
        { 6.0f, 0.0f, 375, 2500 },
        { -6.0f, 0.0f, 2500, 375 },

        // Closer than the minimum distance: less panning
        { 1.0f, 0.0f, 5750, 10000 },
    };

    // All SIMD paths have to apply the gain per channel
    for (int32 steps = 1; steps <= 8; steps *= 2) {
        for (int32 c = 0; c < ARRAY_COUNT(cases); ++c) {
            AudioCommandTestSetup* const test = audio_command_test_create();
            AudioMixer* const mixer = &test->mixers[0];
            audio_mix_test_mixer(mixer);

            thrd_cmd_audio_listener(&test->commands, {100.0f, 5.0f, 100.0f}, {1.0f, 0.0f, 0.0f});
            audio_commands_execute(&test->commands);

            AudioInstance settings = {};
            settings.volume = 1.0f;
            settings.is_positional = true;
            settings.position = {100.0f + cases[c].x, 5.0f, 100.0f + cases[c].z};
            settings.distance_min = 2.0f;
            settings.distance_max = 10.0f;
            audio_mixer_play(mixer, 1, &audio, audio.size, &settings);
            audio_mixer_mix(mixer, TEST_AUDIO_MIX_FRAMES * 4, steps);

            for (int32 j = 0; j < TEST_AUDIO_MIX_FRAMES; j += TEST_AUDIO_MIX_FRAMES - 1) {
                TEST_TRUE(OMS_ABS_I32(_audio_mix_test_output[j * 2] - cases[c].left) <= 1);
                TEST_TRUE(OMS_ABS_I32(_audio_mix_test_output[j * 2 + 1] - cases[c].right) <= 1);
            }

            audio_command_test_free(test);
        }
    }

    // A movement changes the volume smoothly, the movement of the origin doesn't change it
    AudioCommandTestSetup* const test = audio_command_test_create();
    AudioMixer* const mixer = &test->mixers[0];
    audio_mix_test_mixer(mixer);

    AudioInstance settings = {};
    settings.volume = 1.0f;
    settings.is_positional = true;
    settings.distance_min = 2.0f;
    settings.distance_max = 10.0f;
    audio_mixer_play(mixer, 1, &audio, audio.size, &settings);
    audio_mixer_mix(mixer, TEST_AUDIO_MIX_FRAMES * 4, 8);

    thrd_cmd_audio_position(&test->commands, 0, 1, {0.0f, 0.0f, -10.0f});
    audio_commands_execute(&test->commands);
    audio_mixer_mix(mixer, TEST_AUDIO_MIX_FRAMES * 4, 8);

    int32 jump = 0;
    for (int32 j = 1; j < TEST_AUDIO_MIX_FRAMES; ++j) {
        jump = oms_max(jump, OMS_ABS_I32(_audio_mix_test_output[j * 2] - _audio_mix_test_output[(j - 1) * 2]));
    }
    TEST_TRUE(jump > 0 && jump < 1000);
    TEST_EQUALS(_audio_mix_test_output[2 * TEST_AUDIO_MIX_FRAMES - 1], 0);

    thrd_cmd_audio_position(&test->commands, 0, 1, {0.0f, 0.0f, -6.0f});
    audio_commands_execute(&test->commands);
    audio_mixer_mix(mixer, TEST_AUDIO_MIX_FRAMES * 4, 8);
    thrd_cmd_audio_origin_shift(&test->commands, {500.0f, 0.0f, -300.0f});
    audio_commands_execute(&test->commands);
    audio_mixer_mix(mixer, TEST_AUDIO_MIX_FRAMES * 4, 8);
    TEST_TRUE(mixer->listener.position.x == -500.0f && mixer->listener.position.z == 300.0f);
    TEST_EQUALS(_audio_mix_test_output[0], 2500);
    TEST_EQUALS(_audio_mix_test_output[2 * TEST_AUDIO_MIX_FRAMES - 1], 2500);

    audio_command_test_free(test);
}

static void test_audio_instance_replace() {
    AudioCommandTestSetup* const test = audio_command_test_create();
    AudioMixer* const mixer = &test->mixers[0];

    static int16 samples[2];
    Audio audio = {};
    audio.channels = 1;
    audio.size = sizeof(samples);
    audio.data = (byte *) samples;

    // The quietest sound is repeated -> it is never replaced
    for (int32 i = 0; i < TEST_AUDIO_INSTANCES; ++i) {
        AudioInstance settings = {};
        settings.volume = 0.2f + 0.1f * (f32) i;
        settings.effect = i == 0 ? AUDIO_EFFECT_REPEAT : 0;
        audio_mixer_play(mixer, i + 1, &audio, audio.size, &settings);
    }

    AudioInstance settings = {};
    settings.volume = 0.25f;
    audio_mixer_play(mixer, 10, &audio, audio.size, &settings);
    TEST_EQUALS(audio_command_test_find(mixer, 10), NULL);

    settings.volume = 0.45f;
    audio_mixer_play(mixer, 11, &audio, audio.size, &settings);
    TEST_NOT_EQUALS(audio_command_test_find(mixer, 11), NULL);
    TEST_NOT_EQUALS(audio_command_test_find(mixer, 1), NULL);
    TEST_EQUALS(audio_command_test_find(mixer, 2), NULL);
    TEST_EQUALS(audio_command_test_count(mixer), TEST_AUDIO_INSTANCES);

    audio_command_test_free(test);
}

static void test_audio_sound_set_load() {
    AudioCommandTestSetup* const test = audio_command_test_create();

    // The pool is full, the set waits outside of the queue
    ThreadPoolJob* const blocker = thread_pool_add_work_start(&test->pool);
    ThreadPoolJob* const blocker2 = thread_pool_add_work_start(&test->pool);
    thrd_cmd_audio_set_load(&test->commands, 20);
    thrd_cmd_audio_set_load(&test->commands, 20);
    audio_commands_execute(&test->commands);
    TEST_EQUALS(test->sound_sets[0].state, (uint32) AUDIO_SOUND_SET_STATE_WAITING);
    TEST_EQUALS(test->sound_sets[1].state, (uint32) AUDIO_SOUND_SET_STATE_NONE);

    ThreadPoolJob job = {};
    queue_enqueue_end(&test->pool.work_queue, blocker);
    queue_enqueue_end(&test->pool.work_queue, blocker2);
    TEST_TRUE(queue_dequeue(&test->pool.work_queue, &job));
    TEST_TRUE(queue_dequeue(&test->pool.work_queue, &job));
    audio_commands_execute(&test->commands);
    TEST_EQUALS(test->sound_sets[0].state, (uint32) AUDIO_SOUND_SET_STATE_LOADING);
    TEST_TRUE(queue_dequeue(&test->pool.work_queue, &job));
    TEST_EQUALS(job.arg, (void *) &test->sound_sets[0]);

    // Plays that arrive while the set is loading, a stop cancels them
    thrd_cmd_audio_set_play(&test->commands, 20);
    thrd_cmd_audio_stop(&test->commands, 0, 21);
    audio_commands_execute(&test->commands);
    TEST_FALSE(test->sound_sets[0].has_pending);
    thrd_cmd_audio_set_play(&test->commands, 20, 1);
    audio_commands_execute(&test->commands);
    TEST_TRUE(test->sound_sets[0].has_pending);
    TEST_EQUALS(audio_command_test_count(&test->mixers[1]), 0);

    // The set is loaded
    SoundSetEntry sound = { 5, 1 };
    SoundSet set = {};
    set.count = 1;
    set.sounds = &sound;
    set.volume_min = set.volume_max = 0.5f;
    set.pitch_min = set.pitch_max = 1.5f;
    test->sound_sets[0].set = &set;
    test->sound_sets[0].state = AUDIO_SOUND_SET_STATE_READY;
    audio_commands_execute(&test->commands);

    // The id is the one of the set and not of the sound
    const AudioInstance* const instance = audio_command_test_find(&test->mixers[1], 21);
    TEST_NOT_EQUALS(instance, NULL);
    TEST_EQUALS(instance->load.asset_id, 5);
    TEST_TRUE(instance->volume == 0.5f);
    TEST_TRUE(instance->pitch == 1.5f);
    TEST_FALSE(instance->is_positional);

    // Only once
    audio_commands_execute(&test->commands);
    TEST_EQUALS(audio_command_test_count(&test->mixers[1]), 1);

    thrd_cmd_audio_set_play_at(&test->commands, 20, 0, {1.0f, 2.0f, 3.0f}, 1.0f, 9.0f, 0, 0.5f, 77);
    audio_commands_execute(&test->commands);
    const AudioInstance* const positional = audio_command_test_find(&test->mixers[0], 77);
    TEST_NOT_EQUALS(positional, NULL);
    TEST_TRUE(positional->volume == 0.25f);
    TEST_TRUE(positional->is_positional && positional->position.z == 3.0f && positional->distance_max == 9.0f);

    // Not part of the archive
    thrd_cmd_audio_set_play(&test->commands, 30);
    while (queue_dequeue(&test->pool.work_queue, &job)) {}
    audio_commands_execute(&test->commands);
    TEST_TRUE(queue_dequeue(&test->pool.work_queue, &job));
    audio_sound_set_load_work(&job);
    TEST_EQUALS(test->sound_sets[1].state, (uint32) AUDIO_SOUND_SET_STATE_FAILED);
    audio_commands_execute(&test->commands);
    TEST_FALSE(test->sound_sets[1].has_pending);

    audio_command_test_free(test);
}

static void test_audio_emitter() {
    AudioCommandTestSetup* const test = audio_command_test_create();
    AudioMixer* const mixer = &test->mixers[1];

    SoundSetEntry sound = { 5, 1 };
    SoundSet set = {};
    set.count = 1;
    set.sounds = &sound;
    set.volume_min = set.volume_max = 1.0f;
    set.pitch_min = set.pitch_max = 1.0f;
    test->sound_sets[0].set_id = 20;
    test->sound_sets[0].set = &set;
    test->sound_sets[0].state = AUDIO_SOUND_SET_STATE_READY;

    thrd_cmd_audio_listener(&test->commands, {1000.0f, 7.0f, 0.0f}, {1.0f, 0.0f, 0.0f});

    AudioEmitterInfo info = {};
    info.set_id = 20;
    info.mixer_id = 1;
    info.volume = 1.0f;
    info.interval_min = 100;
    info.interval_max = 200;
    info.distance_max = 50.0f;
    info.spread_min = 10.0f;
    info.spread_max = 20.0f;
    thrd_cmd_audio_emitter_start(&test->commands, 3, &info);
    audio_commands_execute(&test->commands);

    // 10 s in steps of 10 ms
    int32 played = 0;
    int32 wrong = 0;
    uint64 last = 0;
    for (uint64 time = 1 * SEC_MICRO; time < 11 * (uint64) SEC_MICRO; time += 10 * MILLI_MICRO) {
        audio_emitters_update(&test->commands, time);

        const AudioInstance* const instance = audio_command_test_find(mixer, -3);
        if (!instance) {
            continue;
        }

        const f32 x = instance->position.x - 1000.0f;
        const f32 distance = sqrtf(x * x + instance->position.z * instance->position.z);
        wrong += instance->distance_max != 50.0f;
        wrong += !instance->is_positional || instance->position.y != 7.0f || distance < 9.9f || distance > 20.1f;
        wrong += last && (time - last < 100 * MILLI_MICRO || time - last > 210 * MILLI_MICRO);

        last = time;
        ++played;

        // The load didn't start or is still queued
        for (int32 i = 0; i < mixer->audio_instances.capacity; ++i) {
            ((AudioInstance *) chunk_element_get(&mixer->audio_instances, i))->load.state = ASSET_AUDIO_LOAD_NONE;
        }
        audio_mixer_remove(mixer, -3);
    }
    TEST_EQUALS(wrong, 0);
    TEST_TRUE(played > 47 && played < 101);

    // The same id moves the emitter and keeps the planned time
    const uint64 next_time = test->emitters[0].next_time;
    info.is_positional = true;
    info.position = {50.0f, 0.0f, 0.0f};
    thrd_cmd_audio_emitter_start(&test->commands, 3, &info);
    audio_commands_execute(&test->commands);
    TEST_EQUALS(test->emitters[0].next_time, next_time);
    TEST_EQUALS(test->emitters[1].id, 0);
    audio_emitters_update(&test->commands, next_time);
    TEST_TRUE(fabsf(audio_command_test_find(mixer, -3)->position.x - 50.0f) <= 20.1f);

    thrd_cmd_audio_emitter_stop(&test->commands, 3);
    audio_commands_execute(&test->commands);
    TEST_EQUALS(test->emitters[0].id, 0);

    audio_command_test_free(test);
}

static void test_audio_emitter_loop() {
    AudioCommandTestSetup* const test = audio_command_test_create();
    AudioMixer* const mixer = &test->mixers[1];

    SoundSetEntry sound = { 5, 1 };
    SoundSet set = {};
    set.count = 1;
    set.sounds = &sound;
    set.volume_min = set.volume_max = 0.5f;
    set.pitch_min = set.pitch_max = 1.0f;
    test->sound_sets[0].set_id = 20;
    test->sound_sets[0].set = &set;
    test->sound_sets[0].state = AUDIO_SOUND_SET_STATE_READY;

    AudioEmitterInfo info = {};
    info.set_id = 20;
    info.mixer_id = 1;
    info.volume = 1.0f;
    info.is_loop = true;
    info.is_positional = true;
    info.position = {5.0f, 0.0f, 0.0f};
    info.distance_max = 50.0f;
    thrd_cmd_audio_emitter_start(&test->commands, 3, &info);
    audio_commands_execute(&test->commands);

    // Only one instance, no matter how often the emitters are updated
    for (uint64 time = 1 * SEC_MICRO; time < 2 * (uint64) SEC_MICRO; time += 10 * MILLI_MICRO) {
        audio_emitters_update(&test->commands, time);
    }
    TEST_EQUALS(audio_command_test_count(mixer), 1);

    const AudioInstance* const instance = audio_command_test_find(mixer, -3);
    TEST_NOT_EQUALS(instance, NULL);
    TEST_EQUALS(instance->load.asset_id, 5);
    TEST_TRUE((instance->effect & AUDIO_EFFECT_REPEAT) != 0);
    TEST_TRUE(instance->volume == 0.5f && instance->position.x == 5.0f);

    // Changed while it plays, the sound isn't restarted
    info.volume = 0.5f;
    info.position = {9.0f, 0.0f, 0.0f};
    info.distance_max = 70.0f;
    thrd_cmd_audio_emitter_start(&test->commands, 3, &info);
    audio_commands_execute(&test->commands);
    audio_emitters_update(&test->commands, 3 * (uint64) SEC_MICRO);
    TEST_EQUALS(audio_command_test_count(mixer), 1);
    TEST_EQUALS(audio_command_test_find(mixer, -3), instance);
    TEST_TRUE(instance->volume == 0.25f && instance->position.x == 9.0f && instance->distance_max == 70.0f);
    TEST_TRUE((instance->effect & AUDIO_EFFECT_REPEAT) != 0);

    // The load didn't start or is still queued
    const_cast<AudioInstance *>(instance)->load.state = ASSET_AUDIO_LOAD_NONE;

    // No repeated sound anymore
    info.is_loop = false;
    info.interval_max = 100;
    thrd_cmd_audio_emitter_start(&test->commands, 3, &info);
    audio_commands_execute(&test->commands);
    TEST_EQUALS(audio_command_test_count(mixer), 0);

    info.is_loop = true;
    thrd_cmd_audio_emitter_start(&test->commands, 3, &info);
    audio_commands_execute(&test->commands);
    audio_emitters_update(&test->commands, 4 * (uint64) SEC_MICRO);
    TEST_EQUALS(audio_command_test_count(mixer), 1);

    const_cast<AudioInstance *>(audio_command_test_find(mixer, -3))->load.state = ASSET_AUDIO_LOAD_NONE;
    thrd_cmd_audio_emitter_stop(&test->commands, 3);
    audio_commands_execute(&test->commands);
    audio_emitters_update(&test->commands, 5 * (uint64) SEC_MICRO);
    TEST_EQUALS(audio_command_test_count(mixer), 0);

    audio_command_test_free(test);
}

static const Audio* audio_command_test_constant() {
    static int16 samples[48000];
    static Audio audio;
    for (int32 i = 0; i < ARRAY_COUNT(samples); ++i) {
        samples[i] = 1000;
    }

    audio.sample_rate = 48000;
    audio.channels = 1;
    audio.size = sizeof(samples);
    audio.data = (byte *) samples;

    return &audio;
}

// Last output of the left channel after the time
static int32 audio_command_test_mix(AudioCommandTestSetup* const test, AudioMixer* const mixer, int32 ms) {
    for (int32 frames = ms * 48; frames > 0; frames -= TEST_AUDIO_MIX_FRAMES) {
        audio_commands_execute(&test->commands);
        audio_mixer_mix(mixer, TEST_AUDIO_MIX_FRAMES * 4, 8);
    }

    return _audio_mix_test_output[(TEST_AUDIO_MIX_FRAMES - 1) * 2];
}

// Function, a macro would evaluate the mix twice
static bool audio_command_test_near(int32 value, int32 expected, int32 tolerance) {
    return value >= expected - tolerance && value <= expected + tolerance;
}

static void test_audio_stop_fade() {
    AudioCommandTestSetup* const test = audio_command_test_create();
    AudioMixer* const mixer = &test->mixers[0];
    audio_mix_test_mixer(mixer);
    const Audio* const audio = audio_command_test_constant();

    AudioInstance settings = {};
    settings.volume = 1.0f;
    settings.effect = AUDIO_EFFECT_REPEAT;

    audio_mixer_play(mixer, 1, audio, audio->size, &settings);
    TEST_EQUALS(audio_command_test_mix(test, mixer, 20), 1000);

    // Without a fade: silent at the end of the next mix, continuous from the last to the first sample
    thrd_cmd_audio_stop(&test->commands, 0, 1);
    TEST_EQUALS(audio_command_test_mix(test, mixer, 1), 0);
    TEST_TRUE(_audio_mix_test_output[0] > 500);
    TEST_EQUALS(mixer->audio_instances.capacity, TEST_AUDIO_INSTANCES);
    for (int32 i = 0; i < TEST_AUDIO_INSTANCES; ++i) {
        TEST_EQUALS(((AudioInstance *) chunk_element_get(&mixer->audio_instances, i))->state, (int32) AUDIO_INSTANCE_STATE_NONE);
    }

    audio_mixer_play(mixer, 1, audio, audio->size, &settings);
    audio_command_test_mix(test, mixer, 20);
    thrd_cmd_audio_stop(&test->commands, 0, 1, 200);
    TEST_TRUE(audio_command_test_near(audio_command_test_mix(test, mixer, 100), 500, 25));

    // The id is free during the fade, the new sound is not part of it
    TEST_EQUALS(audio_mixer_instance_state(mixer, 1), AUDIO_INSTANCE_STATE_NONE);
    audio_mixer_play(mixer, 1, audio, audio->size, &settings);
    TEST_TRUE(audio_command_test_mix(test, mixer, 20) > 1300);
    TEST_EQUALS(audio_command_test_mix(test, mixer, 120), 1000);

    audio_command_test_free(test);
}

static void test_audio_stop_queued() {
    AudioCommandTestSetup* const test = audio_command_test_create();
    AudioMixer* const mixer = &test->mixers[0];
    audio_mix_test_mixer(mixer);
    const Audio* const audio = audio_command_test_constant();

    // Waits for its start time, without a clock it would start immediately
    audio_mixer_clock_update(mixer, time_mu(), 0);
    AudioInstance settings = {};
    settings.volume = 1.0f;
    settings.start_time = time_mu() + 3600 * (uint64) SEC_MICRO;
    audio_mixer_play(mixer, 1, audio, audio->size, &settings);
    TEST_EQUALS(audio_command_test_mix(test, mixer, 20), 0);
    thrd_cmd_audio_stop(&test->commands, 0, 1, 500);
    audio_commands_execute(&test->commands);
    for (int32 i = 0; i < TEST_AUDIO_INSTANCES; ++i) {
        TEST_EQUALS(((AudioInstance *) chunk_element_get(&mixer->audio_instances, i))->state, (int32) AUDIO_INSTANCE_STATE_NONE);
    }

    // Waits for its asset, the slot belongs to the worker until the load ended
    thrd_cmd_audio_play(&test->commands, 5, 0, 0, 1.0f, 2);
    audio_commands_execute(&test->commands);
    AudioInstance* const loading = audio_command_test_find(mixer, 2);
    TEST_NOT_EQUALS(loading, NULL);
    thrd_cmd_audio_stop(&test->commands, 0, 2, 500);
    audio_commands_execute(&test->commands);
    TEST_EQUALS(audio_command_test_count(mixer), 0);
    TEST_EQUALS(loading->load.state, (uint32) ASSET_AUDIO_LOAD_RUNNING);
    loading->load.state = ASSET_AUDIO_LOAD_READY;
    TEST_EQUALS(audio_command_test_mix(test, mixer, 10), 0);
    TEST_EQUALS(loading->state, (int32) AUDIO_INSTANCE_STATE_NONE);

    // Waits for its sound set
    test->sound_sets[0].set_id = 20;
    test->sound_sets[0].state = AUDIO_SOUND_SET_STATE_LOADING;
    thrd_cmd_audio_set_play(&test->commands, 20, 0, 0, 1.0f, 3);
    thrd_cmd_audio_stop(&test->commands, 0, 3);
    audio_commands_execute(&test->commands);
    TEST_FALSE(test->sound_sets[0].has_pending);

    // Everything of one mixer
    AudioEmitterInfo info = {};
    info.set_id = 20;
    info.is_loop = true;
    info.distance_max = 50.0f;
    thrd_cmd_audio_emitter_start(&test->commands, 3, &info);
    info.mixer_id = 1;
    thrd_cmd_audio_emitter_start(&test->commands, 4, &info);
    thrd_cmd_audio_set_play(&test->commands, 20);
    settings.start_time = 0;
    settings.effect = AUDIO_EFFECT_REPEAT;
    audio_mixer_play(mixer, 1, audio, audio->size, &settings);
    audio_mixer_play(mixer, 2, audio, audio->size, &settings);
    audio_mixer_play(&test->mixers[1], 1, audio, audio->size, &settings);
    TEST_EQUALS(audio_command_test_mix(test, mixer, 20), 2000);
    TEST_TRUE(test->sound_sets[0].has_pending);

    thrd_cmd_audio_stop_mixer(&test->commands, 0);
    TEST_EQUALS(audio_command_test_mix(test, mixer, 20), 0);
    TEST_FALSE(test->sound_sets[0].has_pending);
    TEST_EQUALS(test->emitters[0].id, 0);
    TEST_EQUALS(test->emitters[1].id, 4);
    TEST_EQUALS(audio_command_test_count(&test->mixers[1]), 1);

    audio_command_test_free(test);
}

static void test_audio_emitter_stop() {
    AudioCommandTestSetup* const test = audio_command_test_create();
    AudioMixer* const mixer = &test->mixers[1];

    SoundSetEntry sound = { 5, 1 };
    SoundSet set = {};
    set.count = 1;
    set.sounds = &sound;
    set.volume_min = set.volume_max = 1.0f;
    set.pitch_min = set.pitch_max = 1.0f;
    test->sound_sets[0].set_id = 20;
    test->sound_sets[0].set = &set;
    test->sound_sets[0].state = AUDIO_SOUND_SET_STATE_READY;

    AudioEmitterInfo info = {};
    info.set_id = 20;
    info.mixer_id = 1;
    info.volume = 1.0f;
    info.interval_min = 60000;
    info.interval_max = 60000;
    info.distance_max = 50.0f;
    thrd_cmd_audio_emitter_start(&test->commands, 3, &info);
    thrd_cmd_audio_emitter_start(&test->commands, 4, &info);
    audio_commands_execute(&test->commands);
    audio_emitters_update(&test->commands, 1 * SEC_MICRO);
    audio_emitters_update(&test->commands, 100 * (uint64) SEC_MICRO);
    TEST_EQUALS(audio_command_test_count(mixer), 2);

    // The sound of the other emitter with the same set continues
    thrd_cmd_audio_emitter_stop(&test->commands, 3);
    audio_commands_execute(&test->commands);
    TEST_EQUALS(audio_command_test_count(mixer), 1);
    TEST_EQUALS(audio_command_test_find(mixer, -3), NULL);
    TEST_NOT_EQUALS(audio_command_test_find(mixer, -4), NULL);

    audio_command_test_free(test);
}

static void test_audio_focus() {
    AudioCommandTestSetup* const test = audio_command_test_create();
    AudioMixer* const mixer = &test->mixers[0];
    audio_mix_test_mixer(mixer);
    audio_mix_test_mixer(&test->mixers[1]);
    const Audio* const audio = audio_command_test_constant();

    AudioInstance settings = {};
    settings.volume = 1.0f;
    settings.effect = AUDIO_EFFECT_REPEAT;

    // Voice in mixer 0, another sound in both mixers
    audio_mixer_play(mixer, 1, audio, audio->size, &settings);
    audio_mixer_play(mixer, 2, audio, audio->size, &settings);
    audio_mixer_play(&test->mixers[1], 1, audio, audio->size, &settings);
    TEST_EQUALS(audio_command_test_mix(test, mixer, 20), 2000);
    TEST_EQUALS(audio_command_test_mix(test, &test->mixers[1], 20), 1000);

    thrd_cmd_audio_focus_start(&test->commands, 0, 1, 0.25f, 200);
    TEST_TRUE(audio_command_test_near(audio_command_test_mix(test, mixer, 100), 1625, 25));
    TEST_TRUE(audio_command_test_near(audio_command_test_mix(test, mixer, 120), 1250, 1));

    // The same id in another mixer has no focus
    TEST_TRUE(audio_command_test_near(audio_command_test_mix(test, &test->mixers[1], 220), 250, 1));

    // New sounds are quiet from the beginning
    audio_mixer_play(mixer, 3, audio, audio->size, &settings);
    TEST_TRUE(audio_command_test_near(audio_command_test_mix(test, mixer, 1), 1500, 1));
    thrd_cmd_audio_stop(&test->commands, 0, 3);

    // The end of the voice ends the focus
    thrd_cmd_audio_stop(&test->commands, 0, 1);
    TEST_TRUE(audio_command_test_mix(test, mixer, 20) < 400);
    TEST_EQUALS(test->commands.focus_instance_id, 0);
    TEST_TRUE(audio_command_test_near(audio_command_test_mix(test, mixer, 220), 1000, 1));
    TEST_TRUE(audio_command_test_near(audio_command_test_mix(test, &test->mixers[1], 220), 1000, 1));

    // Ended manually while the sound continues
    thrd_cmd_audio_focus_start(&test->commands, 0, 2, 0.0f, 0);
    TEST_EQUALS(audio_command_test_mix(test, &test->mixers[1], 20), 0);
    TEST_EQUALS(audio_command_test_mix(test, mixer, 20), 1000);
    thrd_cmd_audio_focus_stop(&test->commands, 0);
    TEST_EQUALS(audio_command_test_mix(test, &test->mixers[1], 20), 1000);

    // A voice of a set that is still loading keeps the focus
    test->sound_sets[0].set_id = 20;
    test->sound_sets[0].state = AUDIO_SOUND_SET_STATE_LOADING;
    thrd_cmd_audio_set_play(&test->commands, 20, 0, 0, 1.0f, 7);
    thrd_cmd_audio_focus_start(&test->commands, 0, 7);
    audio_commands_execute(&test->commands);
    TEST_EQUALS(test->commands.focus_instance_id, 7);
    test->sound_sets[0].state = AUDIO_SOUND_SET_STATE_FAILED;
    audio_commands_execute(&test->commands);
    TEST_EQUALS(test->commands.focus_instance_id, 0);

    audio_command_test_free(test);
}

// Some programs write other blocks between the format and the samples (e.g. LIST of ffmpeg)
static void test_wav_blocks() {
    const byte wav[] = {
        'R', 'I', 'F', 'F', 52, 0, 0, 0, 'W', 'A', 'V', 'E',
        'f', 'm', 't', ' ', 16, 0, 0, 0, 1, 0, 2, 0, 0x80, 0xBB, 0, 0, 0, 0xEE, 2, 0, 4, 0, 16, 0,
        'L', 'I', 'S', 'T', 3, 0, 0, 0, 9, 9, 9, 0,
        'd', 'a', 't', 'a', 4, 0, 0, 0, 1, 2, 3, 4,
    };

    RingMemory ring = {};
    ring_alloc(&ring, 4096, 4096);

    byte samples[64] = {};
    Audio audio = {};
    audio.data = samples;
    wav_from_data(wav, sizeof(wav), &audio, &ring);
    TEST_EQUALS(audio.size, 4);
    TEST_EQUALS(audio.channels, 2);
    TEST_EQUALS(audio.sample_rate, 48000);
    TEST_EQUALS(memcmp(samples, "\x01\x02\x03\x04", 4), 0);

    // Without samples
    wav_from_data(wav, sizeof(wav) - 12, &audio, &ring);
    TEST_EQUALS(audio.size, 0);

    ring_free(&ring);
}

#ifdef UBER_TEST
    #ifdef main
        #undef main
    #endif
    #define main AudioCommandTest
#endif

int main() {
    TEST_INIT(64);

    TEST_RUN(test_audio_command_queue_full);
    TEST_RUN(test_audio_command_order);
    TEST_RUN(test_audio_command_play);
    TEST_RUN(test_audio_command_replace);
    TEST_RUN(test_audio_command_pool_full);
    TEST_RUN(test_audio_start_time);
    TEST_RUN(test_audio_clock);
    TEST_RUN(test_audio_command_start_time);
    TEST_RUN(test_sound_set_parse);
    TEST_RUN(test_sound_set_pick);
    TEST_RUN(test_audio_pitch);
    TEST_RUN(test_audio_position);
    TEST_RUN(test_audio_instance_replace);
    TEST_RUN(test_audio_sound_set_load);
    TEST_RUN(test_audio_emitter);
    TEST_RUN(test_audio_emitter_loop);
    TEST_RUN(test_audio_stop_fade);
    TEST_RUN(test_audio_stop_queued);
    TEST_RUN(test_audio_emitter_stop);
    TEST_RUN(test_audio_focus);
    TEST_RUN(test_wav_blocks);

    TEST_FINALIZE();

    return 0;
}
