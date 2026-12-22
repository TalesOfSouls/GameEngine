/**
 * Windows audio APIs, included by audio/AudioWrapper.h
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_PLATFORM_WIN32_AUDIO_WRAPPER_H
#define COMS_PLATFORM_WIN32_AUDIO_WRAPPER_H

#include "DirectSound.h"
#include "XAudio2.h"
#include "Wasapi.h"
#include "WinMM.h"

union ApiAudioSetting {
    DirectSoundSetting direct_sound_setting;
    XAudio2Setting xaudio2_setting;
    WasapiSetting wasapi_setting;
    WinMMSetting winmm_setting;
};

#endif
