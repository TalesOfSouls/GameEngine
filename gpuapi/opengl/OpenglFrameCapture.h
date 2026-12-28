/**
 * Copies the finished frame of the window for a screenshot (FrameCapture.h)
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_OPENGL_FRAME_CAPTURE_H
#define COMS_GPUAPI_OPENGL_FRAME_CAPTURE_H

#include "../../stdlib/Stdlib.h"
#include "../../system/FrameCapture.h"
#include "Opengl.h"

/**
 * Must be called right before gpuapi_swap_buffers(), nothing happens without a request
 *
 * @param FrameCapture* capture Request (Window::frame_capture)
 * @param int32         width   Size of the frame in the back buffer
 * @param int32         height
 *
 * @return void
 */
static inline
void opengl_frame_capture(FrameCapture* const capture, int32 width, int32 height) NO_EXCEPT
{
    if (!frame_capture_begin(capture, width, height)) LIKELY {
        return;
    }

    int32 framebuffer = 0;
    int32 pack_buffer = 0;
    glGetIntegerv(GL_READ_FRAMEBUFFER_BINDING, &framebuffer);
    glGetIntegerv(GL_PIXEL_PACK_BUFFER_BINDING, &pack_buffer);

    // Back buffer of the window, 4 byte pixels -> no padding with the default pack alignment
    glBindFramebuffer(GL_READ_FRAMEBUFFER, 0);
    glBindBuffer(GL_PIXEL_PACK_BUFFER, 0);
    glReadPixels(0, 0, width, height, GL_BGRA, GL_UNSIGNED_BYTE, capture->pixels);

    glBindBuffer(GL_PIXEL_PACK_BUFFER, (GLuint) pack_buffer);
    glBindFramebuffer(GL_READ_FRAMEBUFFER, (GLuint) framebuffer);

    frame_capture_end(capture, true, IMAGE_SETTING_PIXEL_BGR | IMAGE_SETTING_BOTTOM_TO_TOP | 4);
}

#endif
