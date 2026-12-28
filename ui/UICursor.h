#pragma once
#ifndef COMS_UI_CURSOR_H
#define COMS_UI_CURSOR_H

#include "../stdlib/Stdlib.h"
#include "attribute/UIAttributeImage.h"
#include "UICore.h"

// 80 bytes
struct UICursor {
    UICore core;
    UIAttributeImage image;

    // RGBA, multiplied with the image: white areas of the image get this color, black areas stay black (e.g. outline)
    uint32 color;
};

#endif
