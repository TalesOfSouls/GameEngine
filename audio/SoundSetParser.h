/**
 * Parser of the sound set text format *.soundtxt (format: SoundSet.h), only used by the tools
 *
 *      SoundSetSource source;
 *      SoundSetError error = {};
 *      if (!sound_set_parse(text, &source, &error)) { ... }
 *
 * The parser doesn't know the asset ids, the caller has to set them (source.sounds[i].asset_id) based on the paths.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_AUDIO_SOUND_SET_PARSER_H
#define COMS_AUDIO_SOUND_SET_PARSER_H

#include "../stdlib/Stdlib.h"
#include "../utils/StringUtils.h"
#include "SoundSet.h"

struct SoundSetError {
    int32 line;
    const char* message;
};

struct SoundSetSource {
    SoundSet set;
    SoundSetEntry sounds[SOUND_SET_MAX_SOUNDS];

    // Paths of the sounds relative to the *.soundtxt file, they point into the text (not null terminated)
    const char* paths[SOUND_SET_MAX_SOUNDS];
    int32 path_lengths[SOUND_SET_MAX_SOUNDS];
};

/**
 * Reads the next word of the line
 *
 * @param const char**  pos     Position in the line, moved behind the word
 * @param int32*        length  Length of the word (0 = end of the line or comment)
 *
 * @return const char* Start of the word
 */
static inline
const char* sound_set_word(const char** const __restrict pos, int32* const __restrict length) NO_EXCEPT
{
    const char* str = *pos;
    while (*str == ' ' || *str == '\t' || *str == '\r') {
        ++str;
    }

    const char* end = str;
    if (str[0] != '/' || str[1] != '/') {
        while (*end != '\0' && *end != ' ' && *end != '\t' && *end != '\r' && *end != '\n') {
            ++end;
        }
    }

    *length = (int32) (end - str);
    *pos = end;

    return str;
}

/**
 * Reads the next word as a number >= 0
 *
 * @param const char**  pos     Position in the line, moved behind the number
 * @param f32*          value   Output
 *
 * @return bool false = the next word is no number
 */
static inline
bool sound_set_number(const char** const __restrict pos, f32* const __restrict value) NO_EXCEPT
{
    int32 length;
    const char* const word = sound_set_word(pos, &length);
    if (!length || *word < '0' || *word > '9') {
        return false;
    }

    const char* end;
    *value = str_to_float(word, &end);

    return end == word + length;
}

/**
 * Reads a range: "min max" or a single number (min = max)
 *
 * @param const char**  pos Position in the line, moved behind the range
 * @param f32*          min Output
 * @param f32*          max Output
 *
 * @return bool false = no valid range
 */
static inline
bool sound_set_range(const char** const __restrict pos, f32* const __restrict min, f32* const __restrict max) NO_EXCEPT
{
    if (!sound_set_number(pos, min)) {
        return false;
    }

    const char* next = *pos;
    int32 length;
    sound_set_word(&next, &length);
    if (!length) {
        *max = *min;

        return true;
    }

    return sound_set_number(pos, max) && *min <= *max;
}

/**
 * Compares a word with a keyword
 *
 * @param const char*   word            Word
 * @param int32         length          Length of the word
 * @param const char*   keyword         Keyword
 * @param int32         keyword_length  Length of the keyword
 *
 * @return bool
 */
static inline
bool sound_set_word_is_equal(const char* word, int32 length, const char* keyword, int32 keyword_length) NO_EXCEPT
{
    return length == keyword_length && memcmp(word, keyword, (size_t) length) == 0;
}

/**
 * Parses one line of the text
 *
 * @param const char*       line    Line
 * @param SoundSetSource*   source  Output
 * @param bool*             started The line "sound_set" was found
 *
 * @return const char* Error message, NULL = success
 */
static
const char* sound_set_parse_line(const char* line, SoundSetSource* const __restrict source, bool* const __restrict started) NO_EXCEPT
{
    SoundSet* const set = &source->set;

    int32 length;
    const char* word = sound_set_word(&line, &length);
    if (!length) {
        return NULL;
    }

    if (!*started) {
        *started = sound_set_word_is_equal(word, length, C_STR_LEN("sound_set"));

        return *started ? NULL : "Expected sound_set";
    }

    if (sound_set_word_is_equal(word, length, C_STR_LEN("mode:"))) {
        word = sound_set_word(&line, &length);
        if (sound_set_word_is_equal(word, length, C_STR_LEN("random"))) {
            set->mode = SOUND_SET_MODE_RANDOM;
        } else if (sound_set_word_is_equal(word, length, C_STR_LEN("shuffle"))) {
            set->mode = SOUND_SET_MODE_SHUFFLE;
        } else if (sound_set_word_is_equal(word, length, C_STR_LEN("sequence"))) {
            set->mode = SOUND_SET_MODE_SEQUENCE;
        } else {
            return "Unknown mode, expected random, shuffle or sequence";
        }
    } else if (sound_set_word_is_equal(word, length, C_STR_LEN("volume:"))) {
        if (!sound_set_range(&line, &set->volume_min, &set->volume_max) || set->volume_max > 1.0f) {
            return "Invalid volume, expected min + max (0.0 - 1.0)";
        }
    } else if (sound_set_word_is_equal(word, length, C_STR_LEN("pitch:"))) {
        if (!sound_set_range(&line, &set->pitch_min, &set->pitch_max)
            || set->pitch_min < SOUND_SET_PITCH_MIN
            || set->pitch_max > SOUND_SET_PITCH_MAX
        ) {
            return "Invalid pitch, expected min + max (0.25 - 4.0)";
        }
    } else if (sound_set_word_is_equal(word, length, C_STR_LEN("sound:"))) {
        if (set->count >= SOUND_SET_MAX_SOUNDS) {
            return "Too many sounds (SOUND_SET_MAX_SOUNDS)";
        }

        word = sound_set_word(&line, &length);
        if (length < (int32) sizeof(".wav") || memcmp(word + length - (sizeof(".wav") - 1), ".wav", sizeof(".wav") - 1) != 0) {
            return "Expected the path of a .wav file";
        }

        source->paths[set->count] = word;
        source->path_lengths[set->count] = length;

        f32 weight = 1.0f;
        const char* option = line;
        word = sound_set_word(&option, &length);
        if (length) {
            line = option;
            if (!sound_set_word_is_equal(word, length, C_STR_LEN("weight:"))
                || !sound_set_number(&line, &weight)
                || weight < 1.0f || weight > 255.0f || weight != (f32) (int32) weight
            ) {
                return "Expected weight: 1 - 255";
            }
        }

        source->sounds[set->count].asset_id = 0;
        source->sounds[set->count].weight = (byte) weight;
        ++set->count;
    } else {
        return "Unknown setting";
    }

    sound_set_word(&line, &length);

    return length ? "Unexpected text at the end of the line" : NULL;
}

/**
 * Parses a sound set
 *
 * @param const char*       text    Text (null terminated), has to exist as long as the paths are used
 * @param SoundSetSource*   source  Output
 * @param SoundSetError*    error   Line + message if the text is invalid
 *
 * @return bool
 */
inline
bool sound_set_parse(
    const char* __restrict text,
    SoundSetSource* const __restrict source,
    SoundSetError* const __restrict error
) NO_EXCEPT
{
    memset(source, 0, sizeof(*source));

    SoundSet* const set = &source->set;
    set->sounds = source->sounds;
    set->volume_min = 1.0f;
    set->volume_max = 1.0f;
    set->pitch_min = 1.0f;
    set->pitch_max = 1.0f;

    bool started = false;
    error->line = 1;

    while (*text) {
        error->message = sound_set_parse_line(text, source, &started);
        if (error->message) {
            return false;
        }

        while (*text && *text != '\n') {
            ++text;
        }

        if (*text) {
            ++text;
            ++error->line;
        }
    }

    if (!set->count) {
        error->message = "The set has no sounds";

        return false;
    }

    return true;
}

#endif
