/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_AUDIO_WRAPPER_H
#define COMS_AUDIO_WRAPPER_H

// union ApiAudioSetting
#if _WIN32
    #include "../platform/win32/audio/AudioWrapper.h"
#elif __ANDROID__
    #include "../platform/android/audio/AudioWrapper.h"
#elif __linux__
    #include "../platform/linux/audio/AudioWrapper.h"
#endif

#endif
