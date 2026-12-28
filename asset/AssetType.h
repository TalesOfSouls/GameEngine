/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_ASSET_TYPE_H
#define COMS_ASSET_TYPE_H

#include "../stdlib/Stdlib.h"

enum AssetType : byte {
    ASSET_TYPE_GENERAL,
    ASSET_TYPE_OBJ,
    ASSET_TYPE_AUDIO,
    ASSET_TYPE_LANGUAGE,
    ASSET_TYPE_FONT,
    ASSET_TYPE_TEXTURE_ATLAS,
    ASSET_TYPE_THEME,
    ASSET_TYPE_IMAGE,

    // Model file: model + materials/animations/particles
    ASSET_TYPE_MODEL,

    // Group of sounds that are played randomly (audio/SoundSet.h)
    ASSET_TYPE_SOUND_SET,

    // Video file (*.ivf), read directly from the archive while it plays (video/VideoPlayer.h), never loaded as an asset
    // The first dependency is its sound (optional)
    ASSET_TYPE_VIDEO,

    ASSET_TYPE_SIZE
};

#endif