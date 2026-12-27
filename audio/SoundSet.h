/**
 * Sound set: a group of interchangeable sounds (e.g. footsteps on grass, birds of a forest)
 *
 * The game plays the set and the audio thread picks one of the sounds with a random volume + pitch.
 * The set only stores the asset ids of its sounds, the sounds are regular audio assets of the archive.
 *
 * A set only describes the recordings. Where they are heard, how far and how often depends on the place in the world
 * and is part of the play command or emitter (AudioEmitterInfo) -> different places can use the same set.
 *
 * Text format (*.soundtxt, SoundSetParser.h), all lines except the sounds are optional:
 *
 *      sound_set
 *          mode: shuffle           // random, shuffle or sequence (SoundSetMode)
 *          volume: 0.7 1.0         // random range, linear gain
 *          pitch: 0.95 1.05        // random range, playback rate (2.0 = one octave higher)
 *
 *          sound: birds/robin.wav weight: 3
 *          sound: birds/owl.wav
 *
 * Binary format (little endian, written by sound_set_to_data()):
 *
 *      byte    mode
 *      byte    count
 *      f32[4]  volume min + max, pitch min + max
 *      { int32 asset id, byte weight } * count
 *
 * The sounds are no archive dependencies: dependencies are loaded completely by the thread that loads the asset
 * and their number is limited (Asset::references).
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_AUDIO_SOUND_SET_H
#define COMS_AUDIO_SOUND_SET_H

#include "../stdlib/Stdlib.h"
#include "../utils/RandomUtils.h"

// Part of the file format, a set with more sounds is rejected by the parser
#define SOUND_SET_MAX_SOUNDS 32

// Size of the binary header + of every sound
#define SOUND_SET_HEADER_SIZE (2 * sizeof(byte) + 4 * sizeof(f32))
#define SOUND_SET_ENTRY_SIZE (sizeof(int32) + sizeof(byte))

// Allowed pitch, outside of it a sound isn't recognizable anymore
#define SOUND_SET_PITCH_MIN 0.25f
#define SOUND_SET_PITCH_MAX 4.0f

enum SoundSetMode : byte {
    // Weighted random, the same sound never plays twice in a row
    SOUND_SET_MODE_RANDOM,

    // Every sound plays as often as its weight before the next round starts
    SOUND_SET_MODE_SHUFFLE,

    // In the order of the file, the weights are ignored
    SOUND_SET_MODE_SEQUENCE,

    SOUND_SET_MODE_SIZE,
};

struct SoundSetEntry {
    int32 asset_id;

    // 1 - 255
    byte weight;
};

// Read only once it is loaded, the state of the selection is part of SoundSetPlayState
struct SoundSet {
    SoundSetMode mode;
    byte count;

    f32 volume_min;
    f32 volume_max;

    f32 pitch_min;
    f32 pitch_max;

    SoundSetEntry* sounds; // is not the owner of the data
};

// All zero = nothing played yet
struct SoundSetPlayState {
    // Index of the last sound + 1
    int32 last;

    // SOUND_SET_MODE_SHUFFLE: how often a sound still plays in this round
    byte remaining[SOUND_SET_MAX_SOUNDS];
};

/**
 * Writes the binary format
 *
 * @param const SoundSet*   set     Sound set
 * @param byte*             data    Output, at least SOUND_SET_HEADER_SIZE + count * SOUND_SET_ENTRY_SIZE bytes
 *
 * @return int32 Written bytes
 */
inline
int32 sound_set_to_data(const SoundSet* const __restrict set, byte* __restrict data) NO_EXCEPT
{
    const byte* const start = data;

    *data++ = (byte) set->mode;
    *data++ = set->count;

    data = write_le(data, set->volume_min);
    data = write_le(data, set->volume_max);
    data = write_le(data, set->pitch_min);
    data = write_le(data, set->pitch_max);

    for (int32 i = 0; i < set->count; ++i) {
        data = write_le(data, set->sounds[i].asset_id);
        *data++ = set->sounds[i].weight;
    }

    return (int32) (data - start);
}

/**
 * Reads the binary format
 *
 * @param const byte*   data    Binary data
 * @param size_t        size    Size of data
 * @param SoundSet*     set     Output, sounds must point to the memory for all sounds
 *
 * @return bool false = the data is damaged
 */
inline
bool sound_set_from_data(const byte* __restrict data, size_t size, SoundSet* const __restrict set) NO_EXCEPT
{
    if (size < SOUND_SET_HEADER_SIZE
        || data[0] >= SOUND_SET_MODE_SIZE
        || data[1] == 0
        || data[1] > SOUND_SET_MAX_SOUNDS
        || size < SOUND_SET_HEADER_SIZE + data[1] * SOUND_SET_ENTRY_SIZE
    ) {
        set->count = 0;

        return false;
    }

    set->mode = (SoundSetMode) *data++;
    set->count = *data++;

    data = read_le(data, &set->volume_min);
    data = read_le(data, &set->volume_max);
    data = read_le(data, &set->pitch_min);
    data = read_le(data, &set->pitch_max);

    for (int32 i = 0; i < set->count; ++i) {
        data = read_le(data, &set->sounds[i].asset_id);
        set->sounds[i].weight = *data++;
    }

    return true;
}

/**
 * Random value of a range
 *
 * @param uint32*   rng State of the random number generator (not 0)
 * @param f32       min Minimum
 * @param f32       max Maximum
 *
 * @return f32
 */
FORCE_INLINE
f32 sound_set_random(uint32* const rng, f32 min, f32 max) NO_EXCEPT
{
    return min + (max - min) * rand_hash_percent(rand_fast(rng));
}

/**
 * Picks the next sound of a set
 *
 * A sound only plays twice in a row if no other sound is left
 * (set with one sound, last sounds of a shuffle round).
 *
 * @param const SoundSet*       set     Sound set (at least one sound)
 * @param SoundSetPlayState*    state   State of the selection
 * @param uint32*               rng     State of the random number generator (not 0)
 *
 * @return int32 Index of the sound
 */
inline
int32 sound_set_pick(
    const SoundSet* const __restrict set,
    SoundSetPlayState* const __restrict state,
    uint32* const __restrict rng
) NO_EXCEPT
{
    ASSERT_TRUE(set->count > 0 && set->count <= SOUND_SET_MAX_SOUNDS);

    // The set may have fewer sounds than before (asset reload)
    const int32 last = state->last <= set->count ? state->last - 1 : -1;

    if (set->mode == SOUND_SET_MODE_SEQUENCE) {
        const int32 next = last + 1 < set->count ? last + 1 : 0;
        state->last = next + 1;

        return next;
    }

    const bool shuffle = set->mode == SOUND_SET_MODE_SHUFFLE;

    uint32 total = 0;
    for (int32 i = 0; i < set->count; ++i) {
        total += shuffle ? state->remaining[i] : set->sounds[i].weight;
    }

    // Next round
    if (shuffle && !total) {
        for (int32 i = 0; i < set->count; ++i) {
            state->remaining[i] = set->sounds[i].weight;
            total += set->sounds[i].weight;
        }
    }

    // Every sound has as many tickets as its weight, the last sound only takes part if it is alone
    const uint32 last_tickets = last < 0 ? 0 : (shuffle ? state->remaining[last] : set->sounds[last].weight);
    const bool skip_last = total > last_tickets;
    if (skip_last) {
        total -= last_tickets;
    }

    uint32 ticket = rand_fast(rng, (int32) total);
    int32 picked = last < 0 ? 0 : last;
    for (int32 i = 0; i < set->count; ++i) {
        if (skip_last && i == last) {
            continue;
        }

        const uint32 tickets = shuffle ? state->remaining[i] : set->sounds[i].weight;
        if (ticket < tickets) {
            picked = i;
            break;
        }

        ticket -= tickets;
    }

    if (shuffle && state->remaining[picked]) {
        --state->remaining[picked];
    }

    state->last = picked + 1;

    return picked;
}

#endif
