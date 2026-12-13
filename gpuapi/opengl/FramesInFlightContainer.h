/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_OPENGL_FRAMES_IN_FLIGHT_CONTAINER_H
#define COMS_GPUAPI_OPENGL_FRAMES_IN_FLIGHT_CONTAINER_H

#include "../../stdlib/Stdlib.h"
#include "OpenglUtils.h"

struct FrameInFlight {
    OpenGLFramebufferData framebuffer;

    // Color texture of the framebuffer (texture id + sampler), owned by the frame (no asset)
    Texture texture;

    // Stencil of framebuffer.depth_stencil_texture as its own texture (a depth stencil texture is sampled either as
    // depth or as stencil), 0 if unused
    uint32 stencil_view;

    GpuFence fence;

    // msaa data (color + depth are renderbuffers, resolved into texture)
    OpenGLFramebufferData framebuffer_msaa;
};

#endif