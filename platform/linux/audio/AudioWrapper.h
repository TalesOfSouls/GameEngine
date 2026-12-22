/**
 * Linux audio APIs, included by audio/AudioWrapper.h
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_LINUX_AUDIO_WRAPPER_H
#define COMS_PLATFORM_LINUX_AUDIO_WRAPPER_H

#include "Alsa.h"
#include "PulseAudio.h"

union ApiAudioSetting {
    AlsaSetting alsa_setting;
    PulseAudioSetting pulse_audio_setting;
};

#endif
