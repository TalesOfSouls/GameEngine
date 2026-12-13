/**
 * Audio output of the Android platform layer (AAudio)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_ANDROID_AUDIO_WRAPPER_H
#define COMS_PLATFORM_ANDROID_AUDIO_WRAPPER_H

#include "../../../stdlib/Stdlib.h"

struct AAudioSetting {
    // AAudioStream*
    void* stream;
};

union ApiAudioSetting {
    AAudioSetting aaudio_setting;
};

#endif
