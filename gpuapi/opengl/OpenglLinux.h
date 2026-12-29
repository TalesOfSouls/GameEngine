/**
 * OpenGL functions + context for linux (EGL, X11 + Wayland), same api as OpenglWin32.h
 *
 * All libraries are loaded at runtime (libEGL, libwayland-egl) -> no dependency on the OpenGL/EGL headers + libraries.
 * EGL also returns the OpenGL 1.x functions (EGL_KHR_get_all_proc_addresses, supported by all desktop drivers).
 *
 * The window was already created (cOMS/platform/linux/Window.cpp) -> on X11 the EGL config must have the visual of the window.
 *
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_OPENGL_LINUX_H
#define COMS_GPUAPI_OPENGL_LINUX_H

#include "../../stdlib/Stdlib.h"
#include "../../log/Log.h"
#include "../../system/Library.h"
#include "../../system/Library.cpp"
#include "../../system/Window.h"
#include "../../platform/linux/DisplayServer.cpp"
#include "../../platform/linux/WaylandFrame.h"
#include "../../utils/StringUtils.h"
#include "OpenglDefines.h"

typedef ptrdiff_t GLsizeiptr;
typedef ptrdiff_t GLintptr;

// BEGIN: EGL/egl.h
#define EGL_ALPHA_SIZE 0x3021
#define EGL_BLUE_SIZE 0x3022
#define EGL_GREEN_SIZE 0x3023
#define EGL_RED_SIZE 0x3024
#define EGL_DEPTH_SIZE 0x3025
#define EGL_STENCIL_SIZE 0x3026
#define EGL_NATIVE_VISUAL_ID 0x302E
#define EGL_SAMPLES 0x3031
#define EGL_SAMPLE_BUFFERS 0x3032
#define EGL_SURFACE_TYPE 0x3033
#define EGL_NONE 0x3038
#define EGL_EXTENSIONS 0x3055
#define EGL_RENDERABLE_TYPE 0x3040
#define EGL_GL_COLORSPACE_SRGB 0x3089
#define EGL_CONTEXT_MAJOR_VERSION 0x3098
#define EGL_GL_COLORSPACE 0x309D
#define EGL_OPENGL_API 0x30A2
#define EGL_CONTEXT_MINOR_VERSION 0x30FB
#define EGL_CONTEXT_OPENGL_PROFILE_MASK 0x30FD
#define EGL_CONTEXT_OPENGL_FORWARD_COMPATIBLE 0x31B1
#define EGL_PLATFORM_X11 0x31D5
#define EGL_PLATFORM_WAYLAND 0x31D8

#define EGL_WINDOW_BIT 0x0004
#define EGL_OPENGL_BIT 0x0008
#define EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT 0x00000001
// END: EGL/egl.h

// BEGIN: Dynamically load EGL
typedef void* (*eglGetProcAddress_t)(const char*);
typedef void* (*eglGetDisplay_t)(void*);
typedef uint32 (*eglInitialize_t)(void*, int32*, int32*);
typedef const char* (*eglQueryString_t)(void*, int32);
typedef uint32 (*eglBindAPI_t)(uint32);
typedef uint32 (*eglChooseConfig_t)(void*, const int32*, void**, int32, int32*);
typedef uint32 (*eglGetConfigAttrib_t)(void*, void*, int32, int32*);
typedef void* (*eglCreateContext_t)(void*, void*, void*, const int32*);
typedef uint32 (*eglDestroyContext_t)(void*, void*);
typedef void* (*eglCreateWindowSurface_t)(void*, void*, uintptr_t, const int32*);
typedef uint32 (*eglDestroySurface_t)(void*, void*);
typedef uint32 (*eglMakeCurrent_t)(void*, void*, void*, void*);
typedef uint32 (*eglSwapBuffers_t)(void*, void*);
typedef uint32 (*eglSwapInterval_t)(void*, int32);
typedef int32 (*eglGetError_t)();
typedef void* (*eglGetCurrentDisplay_t)();
typedef void* (*eglGetPlatformDisplay_t)(uint32, void*, const intptr_t*);
typedef void* (*wl_egl_window_create_t)(void*, int32, int32);
typedef void (*wl_egl_window_destroy_t)(void*);
typedef void (*wl_egl_window_resize_t)(void*, int32, int32, int32, int32);

static eglGetProcAddress_t pEglGetProcAddress = NULL;
static eglGetDisplay_t pEglGetDisplay = NULL;
static eglInitialize_t pEglInitialize = NULL;
static eglBindAPI_t pEglBindApi = NULL;
static eglQueryString_t pEglQueryString = NULL;
static eglChooseConfig_t pEglChooseConfig = NULL;
static eglGetConfigAttrib_t pEglGetConfigAttrib = NULL;
static eglCreateContext_t pEglCreateContext = NULL;
static eglDestroyContext_t pEglDestroyContext = NULL;
static eglCreateWindowSurface_t pEglCreateWindowSurface = NULL;
static eglDestroySurface_t pEglDestroySurface = NULL;
static eglMakeCurrent_t pEglMakeCurrent = NULL;
static eglSwapBuffers_t pEglSwapBuffers = NULL;
static eglSwapInterval_t pEglSwapInterval = NULL;
static eglGetError_t pEglGetError = NULL;
static eglGetCurrentDisplay_t pEglGetCurrentDisplay = NULL;

// EGL 1.5
static eglGetPlatformDisplay_t pEglGetPlatformDisplay = NULL;

static wl_egl_window_create_t pWlEglWindowCreate = NULL;
static wl_egl_window_destroy_t pWlEglWindowDestroy = NULL;
static wl_egl_window_resize_t pWlEglWindowResize = NULL;

static LibraryHandle _egl_lib;
static LibraryHandle _wayland_egl_lib;
// END: Dynamically load EGL

#if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
    #define GL_FUNC_DEFINE(ret, name, params)   \
        typedef ret type_##name params;         \
        static type_##name* name;               \
        static_assert(__COUNTER__ >= 0)
#else
    #define GL_FUNC_DEFINE(ret, name, params)   \
        typedef ret type_##name params;         \
        static type_##name* name
#endif

#if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
    static const int _GL_FUNC_START = __COUNTER__;
#endif

// OpenGL 1.x, exported by OpenGL32.lib on windows
GL_FUNC_DEFINE(void, glBindTexture, (GLenum target, GLuint texture));
GL_FUNC_DEFINE(void, glBlendFunc, (GLenum sfactor, GLenum dfactor));
GL_FUNC_DEFINE(void, glClear, (GLbitfield mask));
GL_FUNC_DEFINE(void, glClearColor, (GLclampf red, GLclampf green, GLclampf blue, GLclampf alpha));
GL_FUNC_DEFINE(void, glCullFace, (GLenum mode));
GL_FUNC_DEFINE(void, glDeleteTextures, (GLsizei n, const GLuint* textures));
GL_FUNC_DEFINE(void, glDepthFunc, (GLenum func));
GL_FUNC_DEFINE(void, glDepthMask, (GLboolean flag));
GL_FUNC_DEFINE(void, glDisable, (GLenum cap));
GL_FUNC_DEFINE(void, glDrawArrays, (GLenum mode, GLint first, GLsizei count));
GL_FUNC_DEFINE(void, glDrawElements, (GLenum mode, GLsizei count, GLenum type, const GLvoid *indices));
GL_FUNC_DEFINE(void, glEnable, (GLenum cap));
GL_FUNC_DEFINE(void, glFinish, (void));
GL_FUNC_DEFINE(void, glFrontFace, (GLenum mode));
GL_FUNC_DEFINE(void, glGenTextures, (GLsizei n, GLuint* textures));
GL_FUNC_DEFINE(GLenum, glGetError, (void));
GL_FUNC_DEFINE(void, glGetIntegerv, (GLenum pname, GLint *params));
GL_FUNC_DEFINE(const GLubyte *, glGetString, (GLenum name));
GL_FUNC_DEFINE(GLboolean, glIsEnabled, (GLenum cap));
GL_FUNC_DEFINE(void, glLogicOp, (GLenum opcode));
GL_FUNC_DEFINE(void, glPixelStorei, (GLenum pname, GLint param));
GL_FUNC_DEFINE(void, glPolygonMode, (GLenum face, GLenum mode));
GL_FUNC_DEFINE(void, glScissor, (GLint x, GLint y, GLsizei width, GLsizei height));
GL_FUNC_DEFINE(void, glStencilFunc, (GLenum func, GLint ref, GLuint mask));
GL_FUNC_DEFINE(void, glStencilMask, (GLuint mask));
GL_FUNC_DEFINE(void, glStencilOp, (GLenum fail, GLenum zfail, GLenum zpass));
GL_FUNC_DEFINE(void, glTexImage2D, (GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const GLvoid *pixels));
GL_FUNC_DEFINE(void, glViewport, (GLint x, GLint y, GLsizei width, GLsizei height));
GL_FUNC_DEFINE(void, glFlush, (void));
GL_FUNC_DEFINE(void, glReadPixels, (GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, GLvoid *pixels));
GL_FUNC_DEFINE(void, glReadBuffer, (GLenum mode));
GL_FUNC_DEFINE(void, glTexParameteri, (GLenum target, GLenum pname, GLint param));
GL_FUNC_DEFINE(void, glTexSubImage2D, (GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLenum type, const GLvoid *pixels));
GL_FUNC_DEFINE(void, glGetFloatv, (GLenum pname, GLfloat *params));
GL_FUNC_DEFINE(void, glClearDepth, (GLclampd depth));
GL_FUNC_DEFINE(void, glClearStencil, (GLint s));
GL_FUNC_DEFINE(void, glColorMask, (GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha));
GL_FUNC_DEFINE(void, glDepthRange, (GLclampd zNear, GLclampd zFar));
GL_FUNC_DEFINE(void, glPolygonOffset, (GLfloat factor, GLfloat units));
GL_FUNC_DEFINE(void, glLineWidth, (GLfloat width));
GL_FUNC_DEFINE(void, glGetTexImage, (GLenum target, GLint level, GLenum format, GLenum type, GLvoid *pixels));
GL_FUNC_DEFINE(void, glHint, (GLenum target, GLenum mode));
GL_FUNC_DEFINE(void, glTexParameterf, (GLenum target, GLenum pname, GLfloat param));

GL_FUNC_DEFINE(const GLubyte*, glGetStringi, (GLenum name, GLuint index));
GL_FUNC_DEFINE(void, glProgramUniform1i, (GLuint program, GLint location, GLint v0));
GL_FUNC_DEFINE(void, glProgramUniform1iv, (GLuint program, GLint location, GLsizei count, const GLint* value));
GL_FUNC_DEFINE(void, glProgramUniform1ui, (GLuint program, GLint location, GLuint v0));
GL_FUNC_DEFINE(void, glProgramUniform1f, (GLuint program, GLint location, GLfloat v0));
GL_FUNC_DEFINE(void, glProgramUniform2fv, (GLuint program, GLint location, GLsizei count, const GLfloat* value));
GL_FUNC_DEFINE(void, glProgramUniform3fv, (GLuint program, GLint location, GLsizei count, const GLfloat* value));
GL_FUNC_DEFINE(void, glProgramUniform4fv, (GLuint program, GLint location, GLsizei count, const GLfloat* value));
GL_FUNC_DEFINE(void, glProgramUniformMatrix2fv, (GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
GL_FUNC_DEFINE(void, glProgramUniformMatrix3fv, (GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
GL_FUNC_DEFINE(void, glProgramUniformMatrix4fv, (GLuint program, GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
GL_FUNC_DEFINE(void, glTexImage2DMultisample, (GLenum target, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height, GLboolean fixedsamplelocations));
GL_FUNC_DEFINE(void, glCreateTextures, (GLenum target, GLsizei n, GLuint* textures));
GL_FUNC_DEFINE(void, glTextureStorage2D, (GLuint texture, GLsizei levels, GLenum internalformat, GLsizei width, GLsizei height));
GL_FUNC_DEFINE(void, glTextureSubImage2D, (GLuint texture, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLenum type, const void *pixels));
GL_FUNC_DEFINE(void, glTextureStorage3D, (GLuint texture, GLsizei levels, GLenum internalformat, GLsizei width, GLsizei height, GLsizei depth));
GL_FUNC_DEFINE(void, glTextureSubImage3D, (GLuint texture, GLint level, GLint xoffset, GLint yoffset, GLint zoffset, GLsizei width, GLsizei height, GLsizei depth, GLenum format, GLenum type, const void *pixels));
GL_FUNC_DEFINE(void, glBindImageTexture, (GLuint unit, GLuint texture, GLint level, GLboolean layered, GLint layer, GLenum access, GLenum format));
GL_FUNC_DEFINE(void, glDispatchCompute, (GLuint num_groups_x, GLuint num_groups_y, GLuint num_groups_z));
GL_FUNC_DEFINE(void, glMemoryBarrier, (GLbitfield barriers));
GL_FUNC_DEFINE(void, glTextureView, (GLuint texture, GLenum target, GLuint origtexture, GLenum internalformat, GLuint minlevel, GLuint numlevels, GLuint minlayer, GLuint numlayers));
GL_FUNC_DEFINE(GLsync, glFenceSync, (GLenum condition, GLbitfield flags));
GL_FUNC_DEFINE(GLenum, glClientWaitSync, (GLsync GLsync, GLbitfield flags, GLuint64 timeout));
GL_FUNC_DEFINE(void, glDeleteSync, (GLsync GLsync));
GL_FUNC_DEFINE(void, glCreateQueries, (GLenum target, GLsizei n, GLuint* ids));
GL_FUNC_DEFINE(void, glDeleteQueries, (GLsizei n, const GLuint* ids));
GL_FUNC_DEFINE(void, glQueryCounter, (GLuint id, GLenum target));
GL_FUNC_DEFINE(void, glGetQueryObjectiv, (GLuint id, GLenum pname, GLint* params));
GL_FUNC_DEFINE(void, glGetQueryObjectui64v, (GLuint id, GLenum pname, GLuint64* params));
GL_FUNC_DEFINE(void, glCreateFramebuffers, (GLsizei n, GLuint* framebuffers));
GL_FUNC_DEFINE(void, glCreateRenderbuffers, (GLsizei n, GLuint* renderbuffers));
GL_FUNC_DEFINE(void, glBindTextureUnit, (GLuint unit, GLuint texture));
GL_FUNC_DEFINE(void, glBindFramebuffer, (GLenum target, GLuint framebuffer));
GL_FUNC_DEFINE(void, glGenFramebuffers, (GLsizei n, GLuint* framebuffers));
GL_FUNC_DEFINE(void, glFramebufferTexture, (GLenum target, GLenum attachment, GLuint texture, GLint level));
GL_FUNC_DEFINE(void, glNamedFramebufferTexture, (GLuint framebuffer, GLenum attachment, GLuint texture, GLint level));
GL_FUNC_DEFINE(void, glNamedFramebufferDrawBuffer, (GLuint framebuffer, GLenum mode));
GL_FUNC_DEFINE(void, glClearNamedFramebufferfv, (GLuint framebuffer, GLenum buffer, GLint drawbuffer, const GLfloat* value));
GL_FUNC_DEFINE(void, glFramebufferTexture2D, (GLenum target, GLenum attachment, GLenum textarget, GLuint texture, GLint level));
GL_FUNC_DEFINE(GLenum, glCheckFramebufferStatus, (GLenum target));
GL_FUNC_DEFINE(GLenum, glCheckNamedFramebufferStatus, (GLuint framebuffer, GLenum target));
GL_FUNC_DEFINE(void, glBlitFramebuffer, (GLint srcX0, GLint srcY0, GLint srcX1, GLint srcY1, GLint dstX0, GLint dstY0, GLint dstX1, GLint dstY1, GLbitfield mask, GLenum filter));
GL_FUNC_DEFINE(void, glBlitNamedFramebuffer, (GLuint readFramebuffer, GLuint drawFramebuffer, GLint srcX0, GLint srcY0, GLint srcX1, GLint srcY1, GLint dstX0, GLint dstY0, GLint dstX1, GLint dstY1, GLbitfield mask, GLenum filter));
GL_FUNC_DEFINE(void, glAttachShader, (GLuint program, GLuint shader));
GL_FUNC_DEFINE(void, glCompileShader, (GLuint shader));
GL_FUNC_DEFINE(GLuint, glCreateProgram, (void));
GL_FUNC_DEFINE(GLuint, glCreateShader, (GLenum type));
GL_FUNC_DEFINE(void, glLinkProgram, (GLuint program));
GL_FUNC_DEFINE(void, glShaderSource, (GLuint shader, GLsizei count, GLchar **string, GLint *length));
GL_FUNC_DEFINE(void, glUseProgram, (GLuint program));
GL_FUNC_DEFINE(void, glGetProgramInfoLog, (GLuint program, GLsizei bufSize, GLsizei *length, GLchar *infoLog));
GL_FUNC_DEFINE(void, glGetShaderInfoLog, (GLuint shader, GLsizei bufSize, GLsizei *length, GLchar *infoLog));
GL_FUNC_DEFINE(void, glValidateProgram, (GLuint program));
GL_FUNC_DEFINE(void, glGetProgramiv, (GLuint program, GLenum pname, GLint *params));
GL_FUNC_DEFINE(GLint, glGetUniformLocation, (GLuint program, const GLchar *name));
GL_FUNC_DEFINE(void, glUniform4fv, (GLint location, GLsizei count, const GLfloat* value));
GL_FUNC_DEFINE(void, glUniform4i, (GLint location, GLint v0, GLint v1, GLint v2, GLint v3));
GL_FUNC_DEFINE(void, glUniform4ui, (GLint location, GLint v0, GLint v1, GLint v2, GLint v3));
GL_FUNC_DEFINE(void, glUniform1i, (GLint location, GLint v0));
GL_FUNC_DEFINE(void, glUniform1ui, (GLint location, GLint v0));
GL_FUNC_DEFINE(void, glUniform1iv, (GLint location, GLsizei count, const GLint* value));
GL_FUNC_DEFINE(void, glUniform1f, (GLint location, GLfloat v0));
GL_FUNC_DEFINE(void, glUniform1fv, (GLint location, GLsizei count, const GLfloat* value));
GL_FUNC_DEFINE(void, glUniform2fv, (GLint location, GLsizei count, const GLfloat* value));
GL_FUNC_DEFINE(void, glUniform3fv, (GLint location, GLsizei count, const GLfloat* value));
GL_FUNC_DEFINE(void, glUniform3f, (GLint location, GLfloat v0, GLfloat v1, GLfloat v2));
GL_FUNC_DEFINE(void, glUniform3iv, (GLint location, GLsizei count, const GLint* value));
GL_FUNC_DEFINE(void, glUniform3i, (GLint location, GLint v0, GLint v1, GLint v2));
GL_FUNC_DEFINE(void, glEnableVertexAttribArray, (GLuint index));
GL_FUNC_DEFINE(void, glEnableVertexArrayAttrib, (GLuint vaobj, GLuint index));
GL_FUNC_DEFINE(void, glVertexArrayAttribIFormat, (GLuint vaobj, GLuint attribindex, GLint size, GLenum type, GLuint relativeoffset));
GL_FUNC_DEFINE(void, glVertexAttribBinding, (GLuint attribindex, GLuint bindingindex));
GL_FUNC_DEFINE(void, glVertexArrayAttribBinding, (GLuint vaobj, GLuint attribindex, GLuint bindingindex));
GL_FUNC_DEFINE(void, glVertexArrayBindingDivisor, (GLuint vaobj, GLuint bindingindex, GLuint divisor));
GL_FUNC_DEFINE(void, glDisableVertexAttribArray, (GLuint index));
GL_FUNC_DEFINE(GLint, glGetAttribLocation, (GLuint program, const GLchar *name));
GL_FUNC_DEFINE(void, glVertexAttribPointer, (GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride, const void *pointer));
GL_FUNC_DEFINE(void, glVertexAttribIPointer,  (GLuint index, GLint size, GLenum type, GLsizei stride, const void *pointer));
GL_FUNC_DEFINE(void, glBindVertexArray, (GLuint array));
GL_FUNC_DEFINE(void, glGenVertexArrays, (GLsizei n, GLuint* arrays));
GL_FUNC_DEFINE(void, glCreateVertexArrays, (GLsizei n, GLuint* arrays));
GL_FUNC_DEFINE(void, glVertexArrayVertexBuffer, (GLuint vaobj, GLuint bindingindex, GLuint buffer, GLintptr offset, GLsizei stride));
GL_FUNC_DEFINE(void, glVertexArrayElementBuffer, (GLuint vaobj, GLuint buffer));
GL_FUNC_DEFINE(void, glCreateBuffers, (GLsizei n, GLuint* buffers));
GL_FUNC_DEFINE(void, glBindBuffer, (GLenum target, GLuint buffer));
GL_FUNC_DEFINE(void, glBindVertexBuffer, (GLuint bindingindex, GLuint buffer, GLintptr offset, GLsizei stride));
GL_FUNC_DEFINE(void, glBindBufferBase, (GLenum target, GLuint index, GLuint buffer));
GL_FUNC_DEFINE(void, glBufferSubData, (GLenum target, GLuint offset, GLsizeiptr size, const void* data));
GL_FUNC_DEFINE(void, glNamedBufferSubData, (GLuint buffer, GLintptr offset, GLsizeiptr size, const void *data));
GL_FUNC_DEFINE(void, glGenBuffers, (GLsizei n, GLuint* buffers));
GL_FUNC_DEFINE(void, glGenRenderbuffers, (GLsizei n, GLuint* renderbuffers));
GL_FUNC_DEFINE(void, glBindRenderbuffer, (GLenum target, GLuint renderbuffer));
GL_FUNC_DEFINE(void, glRenderbufferStorage, (GLenum target, GLenum internalformat, GLsizei width, GLsizei height));
GL_FUNC_DEFINE(void, glNamedRenderbufferStorage, (GLuint renderbuffer, GLenum internalformat, GLsizei width, GLsizei height));
GL_FUNC_DEFINE(void, glRenderbufferStorageMultisample, (GLenum target, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height));
GL_FUNC_DEFINE(void, glNamedRenderbufferStorageMultisample, (GLuint renderbuffer, GLsizei samples, GLenum internalformat, GLsizei width, GLsizei height));
GL_FUNC_DEFINE(void, glFramebufferRenderbuffer, (GLenum target, GLenum attachment, GLenum renderbuffertarget, GLuint renderbuffer));
GL_FUNC_DEFINE(void, glNamedFramebufferRenderbuffer, (GLuint framebuffer, GLenum attachment, GLenum renderbuffertarget, GLuint renderbuffer));
GL_FUNC_DEFINE(void, glBufferData, (GLenum target, GLsizeiptr size, const void *data, GLenum usage));
GL_FUNC_DEFINE(void, glNamedBufferData, (GLuint buffer, GLsizeiptr size, const void *data, GLenum usage));
GL_FUNC_DEFINE(void, glBufferStorage, (GLenum target, GLsizeiptr size, const void *data, GLbitfield flags));
GL_FUNC_DEFINE(void, glNamedBufferStorage, (GLuint buffer, GLsizeiptr size, const void *data, GLbitfield flags));
GL_FUNC_DEFINE(void*, glMapBufferRange, (GLuint buffer, GLintptr offset, GLsizeiptr length, GLbitfield access));
GL_FUNC_DEFINE(void*, glMapNamedBufferRange, (GLenum target, GLintptr offset, GLsizeiptr length, GLbitfield access));
GL_FUNC_DEFINE(void*, glBindBufferRange, (GLenum target, GLuint index, GLuint buffer, GLintptr offset, GLsizeiptr size));
GL_FUNC_DEFINE(void, glCopyBufferSubData, (GLenum readtarget, GLenum writetarget, GLintptr readoffset, GLintptr writeoffset, GLsizeiptr size));
GL_FUNC_DEFINE(void, glCopyNamedBufferSubData, (GLuint readBuffer, GLuint writeBuffer, GLintptr readOffset, GLintptr writeOffset, GLsizeiptr size));
GL_FUNC_DEFINE(void, glUnmapBuffer, (GLenum target));
GL_FUNC_DEFINE(GLboolean, glUnmapNamedBuffer, (GLuint buffer));
GL_FUNC_DEFINE(void, glFlushMappedBufferRange, (GLenum target, GLintptr offset, GLsizeiptr length));
GL_FUNC_DEFINE(void, glFlushMappedNamedBufferRange, (GLuint buffer, GLintptr offset, GLsizeiptr length));
GL_FUNC_DEFINE(void, glActiveTexture, (GLenum texture));
GL_FUNC_DEFINE(void, glDeleteProgram, (GLuint program));
GL_FUNC_DEFINE(void, glDeleteVertexArrays, (GLsizei n, const GLuint* arrays));
GL_FUNC_DEFINE(void, glDeleteShader, (GLuint shader));
GL_FUNC_DEFINE(void, glDeleteFramebuffers, (GLsizei n, const GLuint* framebuffers));
GL_FUNC_DEFINE(void, glDeleteRenderbuffers, (GLsizei n, const GLuint* renderbuffers));
GL_FUNC_DEFINE(void, glDrawBuffers, (GLsizei n, const GLenum *bufs));
GL_FUNC_DEFINE(void, glTexImage3D, (GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLsizei depth, GLint border, GLenum format, GLenum type, const void *pixels));
GL_FUNC_DEFINE(void, glTexSubImage3D, (GLenum target, GLint level, GLint xoffset, GLint yoffset, GLint zoffset, GLsizei width, GLsizei height, GLsizei depth, GLenum format, GLenum type, const void *pixels));
GL_FUNC_DEFINE(void, glDrawElementsBaseVertex, (GLenum mode, GLsizei count, GLenum type, const void *indices, GLint basevertex));
GL_FUNC_DEFINE(void, glGenerateMipmap, (GLenum target));
GL_FUNC_DEFINE(void, glGenerateTextureMipmap, (GLuint texture));
GL_FUNC_DEFINE(void, glDetachShader, (GLuint program, GLuint shader));
GL_FUNC_DEFINE(void, glDeleteBuffers, (GLsizei n, const GLuint* buffers));
GL_FUNC_DEFINE(void, glUniformMatrix2fv, (GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
GL_FUNC_DEFINE(void, glUniformMatrix3fv, (GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
GL_FUNC_DEFINE(void, glUniformMatrix4fv, (GLint location, GLsizei count, GLboolean transpose, const GLfloat* value));
GL_FUNC_DEFINE(void, glGetShaderiv, (GLuint shader, GLenum pname, GLint* param));
GL_FUNC_DEFINE(void, glDrawArraysInstanced, (GLenum mode, GLint first, GLsizei count, GLsizei instancecount));
GL_FUNC_DEFINE(void, glMultiDrawArraysIndirect, (GLenum mode, const void* indirect, GLsizei drawcount, GLsizei stride));
GL_FUNC_DEFINE(void, glMultiDrawElementsIndirect, (GLenum mode, GLenum type, const void* indirect, GLsizei drawcount, GLsizei stride));
GL_FUNC_DEFINE(void, glDrawElementsInstancedBaseInstance, (GLenum mode, GLsizei count, GLenum type, const void* indices, GLsizei instancecount, GLuint baseinstance));
GL_FUNC_DEFINE(void, glDrawElementsInstanced, (GLenum mode, GLint count, GLenum type, const void* indices, GLsizei instancecount));
GL_FUNC_DEFINE(void, glProgramParameteri, (GLuint program, GLenum pname, GLint value));
GL_FUNC_DEFINE(void, glGetProgramBinary, (GLuint program, GLsizei bufSize, GLsizei *length, GLenum *binaryFormat, void *binary));
GL_FUNC_DEFINE(void, glProgramBinary, (GLuint program, GLenum binaryFormat, const void *binary, GLsizei length));
GL_FUNC_DEFINE(void, glTextureParameteri, (GLuint texture, GLenum pname, GLint param));
typedef void gl_debug_callback(GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei length, const GLchar* message, const void* userParam);
GL_FUNC_DEFINE(void, glDebugMessageCallback, (gl_debug_callback* callback, const void* userParam));
GL_FUNC_DEFINE(void, glMakeBufferResidentNV, (GLenum target, GLenum access));
GL_FUNC_DEFINE(void, glMakeBufferNonResidentNV, (GLenum target));
GL_FUNC_DEFINE(void, glGetBufferParameterui64vNV, (GLenum target, GLenum pname, GLuint64EXT* params));
GL_FUNC_DEFINE(void, glVertexAttribFormatNV, (GLuint index, GLint size, GLenum type, GLboolean normalized, GLsizei stride));
GL_FUNC_DEFINE(void, glVertexAttribFormat, (GLuint attribindex, GLint size, GLenum type, GLboolean normalized, GLuint relativeoffset));
GL_FUNC_DEFINE(void, glVertexArrayAttribFormat, (GLuint vaobj, GLuint attribindex, GLint size, GLenum type, GLboolean normalized, GLuint relativeoffset));
GL_FUNC_DEFINE(void, glVertexAttribIFormat, (GLuint attribindex, GLint size, GLenum type, GLuint relativeoffset));
GL_FUNC_DEFINE(void, glObjectLabel, (GLenum identifier, GLuint name, GLsizei length, const GLchar* label));
GL_FUNC_DEFINE(void, glObjectPtrLabel, (void* identifier, GLsizei length, const GLchar* label));
GL_FUNC_DEFINE(void, glPushDebugGroup, (GLenum source, GLuint id, GLsizei length, const GLchar * message));
GL_FUNC_DEFINE(void, glPopDebugGroup, ());

#if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
    static const int _GL_FUNC_COUNT = __COUNTER__ - _GL_FUNC_START - 1;
#endif

struct OpenglRenderer {
    // EGLDisplay, EGLContext, EGLSurface
    void* egl_display;
    void* egl_context;
    void* egl_surface;

    // EGLConfig of the context, shared contexts must use the same
    void* egl_config;

    // Wayland: wl_egl_window + its size (the buffers don't follow the size of the window automatically)
    void* wl_window;
    int32 wl_width;
    int32 wl_height;

    // Connection of the window
    DisplayServer* display_server;

    // The library handles are per module -> a hot reloaded library takes them over with opengl_reload()
    LibraryHandle egl_lib;
    LibraryHandle wayland_egl_lib;
};

static inline
bool gl_has_extension(const char* name) NO_EXCEPT
{
    int32 n = 0;
    glGetIntegerv(GL_NUM_EXTENSIONS, &n);

    for (int i = 0; i < n; ++i) {
        const char* e = (const char*) glGetStringi(GL_EXTENSIONS, i);
        if (str_compare(e, name) == 0) {
            return true;
        }
    }

    return false;
}

static inline
bool opengl_has_egl_extension(void* const egl_display, const char* const name) NO_EXCEPT
{
    const char* const extensions = pEglQueryString ? pEglQueryString(egl_display, EGL_EXTENSIONS) : NULL;

    return extensions && str_find(extensions, name);
}

/**
 * Binds the EGL functions of the loaded libraries (per module, again after a hot reload)
 */
static inline
bool opengl_init_egl() NO_EXCEPT
{
    pEglGetProcAddress = (eglGetProcAddress_t) library_dyn_proc(_egl_lib, "eglGetProcAddress");
    pEglGetDisplay = (eglGetDisplay_t) library_dyn_proc(_egl_lib, "eglGetDisplay");
    pEglInitialize = (eglInitialize_t) library_dyn_proc(_egl_lib, "eglInitialize");
    pEglBindApi = (eglBindAPI_t) library_dyn_proc(_egl_lib, "eglBindAPI");
    pEglChooseConfig = (eglChooseConfig_t) library_dyn_proc(_egl_lib, "eglChooseConfig");
    pEglGetConfigAttrib = (eglGetConfigAttrib_t) library_dyn_proc(_egl_lib, "eglGetConfigAttrib");
    pEglCreateContext = (eglCreateContext_t) library_dyn_proc(_egl_lib, "eglCreateContext");
    pEglDestroyContext = (eglDestroyContext_t) library_dyn_proc(_egl_lib, "eglDestroyContext");
    pEglCreateWindowSurface = (eglCreateWindowSurface_t) library_dyn_proc(_egl_lib, "eglCreateWindowSurface");
    pEglDestroySurface = (eglDestroySurface_t) library_dyn_proc(_egl_lib, "eglDestroySurface");
    pEglMakeCurrent = (eglMakeCurrent_t) library_dyn_proc(_egl_lib, "eglMakeCurrent");
    pEglSwapBuffers = (eglSwapBuffers_t) library_dyn_proc(_egl_lib, "eglSwapBuffers");
    pEglSwapInterval = (eglSwapInterval_t) library_dyn_proc(_egl_lib, "eglSwapInterval");
    pEglGetError = (eglGetError_t) library_dyn_proc(_egl_lib, "eglGetError");
    pEglGetCurrentDisplay = (eglGetCurrentDisplay_t) library_dyn_proc(_egl_lib, "eglGetCurrentDisplay");

    if (!pEglGetProcAddress || !pEglGetDisplay || !pEglInitialize || !pEglBindApi
        || !pEglChooseConfig || !pEglGetConfigAttrib || !pEglCreateContext || !pEglDestroyContext
        || !pEglCreateWindowSurface || !pEglDestroySurface || !pEglMakeCurrent || !pEglSwapBuffers
        || !pEglSwapInterval || !pEglGetError || !pEglGetCurrentDisplay
    ) {
        LOG_1("[ERROR] EGL: Missing functions in libEGL");

        return false;
    }

    pEglQueryString = (eglQueryString_t) library_dyn_proc(_egl_lib, "eglQueryString");

    // Optional (EGL 1.5 or EXT_platform_base)
    pEglGetPlatformDisplay = (eglGetPlatformDisplay_t) library_dyn_proc(_egl_lib, "eglGetPlatformDisplay");
    if (!pEglGetPlatformDisplay) {
        pEglGetPlatformDisplay = (eglGetPlatformDisplay_t) pEglGetProcAddress("eglGetPlatformDisplayEXT");
    }

    if (_wayland_egl_lib) {
        pWlEglWindowCreate = (wl_egl_window_create_t) library_dyn_proc(_wayland_egl_lib, "wl_egl_window_create");
        pWlEglWindowDestroy = (wl_egl_window_destroy_t) library_dyn_proc(_wayland_egl_lib, "wl_egl_window_destroy");
        pWlEglWindowResize = (wl_egl_window_resize_t) library_dyn_proc(_wayland_egl_lib, "wl_egl_window_resize");
    }

    return true;
}

/**
 * Loads EGL
 *
 * The libraries stay loaded until opengl_destroy(), calling it again only binds the functions
 *
 * @return bool True if EGL is available
 */
bool gl_extensions_load() NO_EXCEPT
{
    if (!_egl_lib
        && !library_dyn_load(&_egl_lib, "libEGL.so.1")
        && !library_dyn_load(&_egl_lib, "libEGL.so")
    ) {
        LOG_1("[ERROR] Couldn't load libEGL");

        return false;
    }

    // Only needed for wayland
    if (!_wayland_egl_lib && !library_dyn_load(&_wayland_egl_lib, "libwayland-egl.so.1")) {
        library_dyn_load(&_wayland_egl_lib, "libwayland-egl.so");
    }

    return opengl_init_egl();
}

/**
 * Takes over the libraries of a renderer that was created by another version of this module (hot reload)
 *
 * @param const OpenglRenderer* context Renderer
 *
 * @return void
 */
static inline
void opengl_reload(const OpenglRenderer* const context) NO_EXCEPT
{
    _egl_lib = context->egl_lib;
    _wayland_egl_lib = context->wayland_egl_lib;

    opengl_init_egl();
    display_server_bind(context->display_server);
}

const int32 _linux_opengl_attribs[] = {
    EGL_CONTEXT_MAJOR_VERSION, 4,
    EGL_CONTEXT_MINOR_VERSION, 6,
    EGL_CONTEXT_OPENGL_FORWARD_COMPATIBLE, 1,
    EGL_CONTEXT_OPENGL_PROFILE_MASK, EGL_CONTEXT_OPENGL_CORE_PROFILE_BIT,
    EGL_NONE,
};

static inline
void opengl_init_gl() NO_EXCEPT
{
    glBindTexture = (type_glBindTexture *) pEglGetProcAddress("glBindTexture");
    glBlendFunc = (type_glBlendFunc *) pEglGetProcAddress("glBlendFunc");
    glClear = (type_glClear *) pEglGetProcAddress("glClear");
    glClearColor = (type_glClearColor *) pEglGetProcAddress("glClearColor");
    glCullFace = (type_glCullFace *) pEglGetProcAddress("glCullFace");
    glDeleteTextures = (type_glDeleteTextures *) pEglGetProcAddress("glDeleteTextures");
    glDepthFunc = (type_glDepthFunc *) pEglGetProcAddress("glDepthFunc");
    glDepthMask = (type_glDepthMask *) pEglGetProcAddress("glDepthMask");
    glDisable = (type_glDisable *) pEglGetProcAddress("glDisable");
    glDrawArrays = (type_glDrawArrays *) pEglGetProcAddress("glDrawArrays");
    glDrawElements = (type_glDrawElements *) pEglGetProcAddress("glDrawElements");
    glEnable = (type_glEnable *) pEglGetProcAddress("glEnable");
    glFinish = (type_glFinish *) pEglGetProcAddress("glFinish");
    glFrontFace = (type_glFrontFace *) pEglGetProcAddress("glFrontFace");
    glGenTextures = (type_glGenTextures *) pEglGetProcAddress("glGenTextures");
    glGetError = (type_glGetError *) pEglGetProcAddress("glGetError");
    glGetIntegerv = (type_glGetIntegerv *) pEglGetProcAddress("glGetIntegerv");
    glGetString = (type_glGetString *) pEglGetProcAddress("glGetString");
    glIsEnabled = (type_glIsEnabled *) pEglGetProcAddress("glIsEnabled");
    glLogicOp = (type_glLogicOp *) pEglGetProcAddress("glLogicOp");
    glPixelStorei = (type_glPixelStorei *) pEglGetProcAddress("glPixelStorei");
    glPolygonMode = (type_glPolygonMode *) pEglGetProcAddress("glPolygonMode");
    glScissor = (type_glScissor *) pEglGetProcAddress("glScissor");
    glStencilFunc = (type_glStencilFunc *) pEglGetProcAddress("glStencilFunc");
    glStencilMask = (type_glStencilMask *) pEglGetProcAddress("glStencilMask");
    glStencilOp = (type_glStencilOp *) pEglGetProcAddress("glStencilOp");
    glTexImage2D = (type_glTexImage2D *) pEglGetProcAddress("glTexImage2D");
    glViewport = (type_glViewport *) pEglGetProcAddress("glViewport");
    glFlush = (type_glFlush *) pEglGetProcAddress("glFlush");
    glReadPixels = (type_glReadPixels *) pEglGetProcAddress("glReadPixels");
    glReadBuffer = (type_glReadBuffer *) pEglGetProcAddress("glReadBuffer");
    glTexParameteri = (type_glTexParameteri *) pEglGetProcAddress("glTexParameteri");
    glTexSubImage2D = (type_glTexSubImage2D *) pEglGetProcAddress("glTexSubImage2D");
    glGetFloatv = (type_glGetFloatv *) pEglGetProcAddress("glGetFloatv");
    glClearDepth = (type_glClearDepth *) pEglGetProcAddress("glClearDepth");
    glClearStencil = (type_glClearStencil *) pEglGetProcAddress("glClearStencil");
    glColorMask = (type_glColorMask *) pEglGetProcAddress("glColorMask");
    glDepthRange = (type_glDepthRange *) pEglGetProcAddress("glDepthRange");
    glPolygonOffset = (type_glPolygonOffset *) pEglGetProcAddress("glPolygonOffset");
    glLineWidth = (type_glLineWidth *) pEglGetProcAddress("glLineWidth");
    glGetTexImage = (type_glGetTexImage *) pEglGetProcAddress("glGetTexImage");
    glHint = (type_glHint *) pEglGetProcAddress("glHint");
    glTexParameterf = (type_glTexParameterf *) pEglGetProcAddress("glTexParameterf");

    glGetStringi = (type_glGetStringi *) pEglGetProcAddress("glGetStringi");
    glProgramUniform1i = (type_glProgramUniform1i *) pEglGetProcAddress("glProgramUniform1i");
    glProgramUniform1iv = (type_glProgramUniform1iv *) pEglGetProcAddress("glProgramUniform1iv");
    glProgramUniform1ui = (type_glProgramUniform1ui *) pEglGetProcAddress("glProgramUniform1ui");
    glProgramUniform1f = (type_glProgramUniform1f *) pEglGetProcAddress("glProgramUniform1f");
    glProgramUniform2fv = (type_glProgramUniform2fv *) pEglGetProcAddress("glProgramUniform2fv");
    glProgramUniform3fv = (type_glProgramUniform3fv *) pEglGetProcAddress("glProgramUniform3fv");
    glProgramUniform4fv = (type_glProgramUniform4fv *) pEglGetProcAddress("glProgramUniform4fv");
    glProgramUniformMatrix2fv = (type_glProgramUniformMatrix2fv *) pEglGetProcAddress("glProgramUniformMatrix2fv");
    glProgramUniformMatrix3fv = (type_glProgramUniformMatrix3fv *) pEglGetProcAddress("glProgramUniformMatrix3fv");
    glProgramUniformMatrix4fv = (type_glProgramUniformMatrix4fv *) pEglGetProcAddress("glProgramUniformMatrix4fv");
    glTexImage2DMultisample = (type_glTexImage2DMultisample *) pEglGetProcAddress("glTexImage2DMultisample");
    glCreateTextures = (type_glCreateTextures *) pEglGetProcAddress("glCreateTextures");
    glTextureStorage2D = (type_glTextureStorage2D *) pEglGetProcAddress("glTextureStorage2D");
    glTextureSubImage2D = (type_glTextureSubImage2D *) pEglGetProcAddress("glTextureSubImage2D");
    glTextureStorage3D = (type_glTextureStorage3D *) pEglGetProcAddress("glTextureStorage3D");
    glTextureSubImage3D = (type_glTextureSubImage3D *) pEglGetProcAddress("glTextureSubImage3D");
    glBindImageTexture = (type_glBindImageTexture *) pEglGetProcAddress("glBindImageTexture");
    glDispatchCompute = (type_glDispatchCompute *) pEglGetProcAddress("glDispatchCompute");
    glMemoryBarrier = (type_glMemoryBarrier *) pEglGetProcAddress("glMemoryBarrier");
    glTextureView = (type_glTextureView *) pEglGetProcAddress("glTextureView");
    glFenceSync = (type_glFenceSync *) pEglGetProcAddress("glFenceSync");
    glClientWaitSync = (type_glClientWaitSync *) pEglGetProcAddress("glClientWaitSync");
    glDeleteSync = (type_glDeleteSync *) pEglGetProcAddress("glDeleteSync");
    glCreateQueries = (type_glCreateQueries *) pEglGetProcAddress("glCreateQueries");
    glDeleteQueries = (type_glDeleteQueries *) pEglGetProcAddress("glDeleteQueries");
    glQueryCounter = (type_glQueryCounter *) pEglGetProcAddress("glQueryCounter");
    glGetQueryObjectiv = (type_glGetQueryObjectiv *) pEglGetProcAddress("glGetQueryObjectiv");
    glGetQueryObjectui64v = (type_glGetQueryObjectui64v *) pEglGetProcAddress("glGetQueryObjectui64v");
    glCreateFramebuffers = (type_glCreateFramebuffers *) pEglGetProcAddress("glCreateFramebuffers");
    glCreateRenderbuffers = (type_glCreateRenderbuffers *) pEglGetProcAddress("glCreateRenderbuffers");
    glBindTextureUnit = (type_glBindTextureUnit *) pEglGetProcAddress("glBindTextureUnit");
    glBindFramebuffer = (type_glBindFramebuffer *) pEglGetProcAddress("glBindFramebuffer");
    glGenFramebuffers = (type_glGenFramebuffers *) pEglGetProcAddress("glGenFramebuffers");
    glFramebufferTexture = (type_glFramebufferTexture *) pEglGetProcAddress("glFramebufferTexture");
    glNamedFramebufferTexture = (type_glNamedFramebufferTexture *) pEglGetProcAddress("glNamedFramebufferTexture");
    glNamedFramebufferDrawBuffer = (type_glNamedFramebufferDrawBuffer *) pEglGetProcAddress("glNamedFramebufferDrawBuffer");
    glClearNamedFramebufferfv = (type_glClearNamedFramebufferfv *) pEglGetProcAddress("glClearNamedFramebufferfv");
    glFramebufferTexture2D = (type_glFramebufferTexture2D *) pEglGetProcAddress("glFramebufferTexture2D");
    glCheckFramebufferStatus = (type_glCheckFramebufferStatus *) pEglGetProcAddress("glCheckFramebufferStatus");
    glCheckNamedFramebufferStatus = (type_glCheckNamedFramebufferStatus *) pEglGetProcAddress("glCheckNamedFramebufferStatus");
    glBlitFramebuffer = (type_glBlitFramebuffer *) pEglGetProcAddress("glBlitFramebuffer");
    glBlitNamedFramebuffer = (type_glBlitNamedFramebuffer *) pEglGetProcAddress("glBlitNamedFramebuffer");
    glAttachShader = (type_glAttachShader *) pEglGetProcAddress("glAttachShader");
    glCompileShader = (type_glCompileShader *) pEglGetProcAddress("glCompileShader");
    glCreateProgram = (type_glCreateProgram *) pEglGetProcAddress("glCreateProgram");
    glCreateShader = (type_glCreateShader *) pEglGetProcAddress("glCreateShader");
    glLinkProgram = (type_glLinkProgram *) pEglGetProcAddress("glLinkProgram");
    glShaderSource = (type_glShaderSource *) pEglGetProcAddress("glShaderSource");
    glUseProgram = (type_glUseProgram *) pEglGetProcAddress("glUseProgram");
    glGetProgramInfoLog = (type_glGetProgramInfoLog *) pEglGetProcAddress("glGetProgramInfoLog");
    glGetShaderInfoLog = (type_glGetShaderInfoLog *) pEglGetProcAddress("glGetShaderInfoLog");
    glValidateProgram = (type_glValidateProgram *) pEglGetProcAddress("glValidateProgram");
    glGetProgramiv = (type_glGetProgramiv *) pEglGetProcAddress("glGetProgramiv");
    glGetUniformLocation = (type_glGetUniformLocation *) pEglGetProcAddress("glGetUniformLocation");
    glUniform4fv = (type_glUniform4fv *) pEglGetProcAddress("glUniform4fv");
    glUniform4i = (type_glUniform4i *) pEglGetProcAddress("glUniform4i");
    glUniform4ui = (type_glUniform4ui *) pEglGetProcAddress("glUniform4ui");
    glUniform1i = (type_glUniform1i *) pEglGetProcAddress("glUniform1i");
    glUniform1ui = (type_glUniform1ui *) pEglGetProcAddress("glUniform1ui");
    glUniform1iv = (type_glUniform1iv *) pEglGetProcAddress("glUniform1iv");
    glUniform1f = (type_glUniform1f *) pEglGetProcAddress("glUniform1f");
    glUniform1fv = (type_glUniform1fv *) pEglGetProcAddress("glUniform1fv");
    glUniform2fv = (type_glUniform2fv *) pEglGetProcAddress("glUniform2fv");
    glUniform3fv = (type_glUniform3fv *) pEglGetProcAddress("glUniform3fv");
    glUniform3iv = (type_glUniform3iv *) pEglGetProcAddress("glUniform3iv");
    glUniform3i = (type_glUniform3i *) pEglGetProcAddress("glUniform3i");
    glUniform3f = (type_glUniform3f *) pEglGetProcAddress("glUniform3f");
    glEnableVertexAttribArray = (type_glEnableVertexAttribArray *) pEglGetProcAddress("glEnableVertexAttribArray");
    glEnableVertexArrayAttrib = (type_glEnableVertexArrayAttrib *) pEglGetProcAddress("glEnableVertexArrayAttrib");
    glVertexAttribBinding = (type_glVertexAttribBinding *) pEglGetProcAddress("glVertexAttribBinding");
    glVertexArrayAttribBinding = (type_glVertexArrayAttribBinding *) pEglGetProcAddress("glVertexArrayAttribBinding");
    glVertexArrayBindingDivisor = (type_glVertexArrayBindingDivisor *) pEglGetProcAddress("glVertexArrayBindingDivisor");
    glVertexArrayAttribIFormat = (type_glVertexArrayAttribIFormat *) pEglGetProcAddress("glVertexArrayAttribIFormat");
    glDisableVertexAttribArray = (type_glDisableVertexAttribArray *) pEglGetProcAddress("glDisableVertexAttribArray");
    glGetAttribLocation = (type_glGetAttribLocation *) pEglGetProcAddress("glGetAttribLocation");
    glVertexAttribPointer = (type_glVertexAttribPointer *) pEglGetProcAddress("glVertexAttribPointer");
    glVertexAttribIPointer = (type_glVertexAttribIPointer *) pEglGetProcAddress("glVertexAttribIPointer");
    glBindVertexArray = (type_glBindVertexArray *) pEglGetProcAddress("glBindVertexArray");
    glGenVertexArrays = (type_glGenVertexArrays *) pEglGetProcAddress("glGenVertexArrays");
    glCreateVertexArrays = (type_glCreateVertexArrays *) pEglGetProcAddress("glCreateVertexArrays");
    glVertexArrayVertexBuffer = (type_glVertexArrayVertexBuffer *) pEglGetProcAddress("glVertexArrayVertexBuffer");
    glVertexArrayElementBuffer = (type_glVertexArrayElementBuffer *) pEglGetProcAddress("glVertexArrayElementBuffer");
    glCreateBuffers = (type_glCreateBuffers *) pEglGetProcAddress("glCreateBuffers");
    glBindBuffer = (type_glBindBuffer *) pEglGetProcAddress("glBindBuffer");
    glBindVertexBuffer = (type_glBindVertexBuffer *) pEglGetProcAddress("glBindVertexBuffer");
    glBindBufferBase = (type_glBindBufferBase *) pEglGetProcAddress("glBindBufferBase");
    glBufferSubData = (type_glBufferSubData *) pEglGetProcAddress("glBufferSubData");
    glNamedBufferSubData = (type_glNamedBufferSubData *) pEglGetProcAddress("glNamedBufferSubData");
    glGenBuffers = (type_glGenBuffers *) pEglGetProcAddress("glGenBuffers");
    glGenRenderbuffers = (type_glGenRenderbuffers *) pEglGetProcAddress("glGenRenderbuffers");
    glBindRenderbuffer = (type_glBindRenderbuffer *) pEglGetProcAddress("glBindRenderbuffer");
    glRenderbufferStorage = (type_glRenderbufferStorage *) pEglGetProcAddress("glRenderbufferStorage");
    glNamedRenderbufferStorage = (type_glNamedRenderbufferStorage *) pEglGetProcAddress("glNamedRenderbufferStorage");
    glRenderbufferStorageMultisample = (type_glRenderbufferStorageMultisample *) pEglGetProcAddress("glRenderbufferStorageMultisample");
    glNamedRenderbufferStorageMultisample = (type_glNamedRenderbufferStorageMultisample *) pEglGetProcAddress("glNamedRenderbufferStorageMultisample");
    glFramebufferRenderbuffer = (type_glFramebufferRenderbuffer *) pEglGetProcAddress("glFramebufferRenderbuffer");
    glNamedFramebufferRenderbuffer = (type_glNamedFramebufferRenderbuffer *) pEglGetProcAddress("glNamedFramebufferRenderbuffer");
    glBufferData = (type_glBufferData *) pEglGetProcAddress("glBufferData");
    glNamedBufferData = (type_glNamedBufferData *) pEglGetProcAddress("glNamedBufferData");
    glBufferStorage = (type_glBufferStorage *) pEglGetProcAddress("glBufferStorage");
    glNamedBufferStorage = (type_glNamedBufferStorage *) pEglGetProcAddress("glNamedBufferStorage");
    glMapBufferRange = (type_glMapBufferRange *) pEglGetProcAddress("glMapBufferRange");
    glMapNamedBufferRange = (type_glMapNamedBufferRange *) pEglGetProcAddress("glMapNamedBufferRange");
    glBindBufferRange = (type_glBindBufferRange *) pEglGetProcAddress("glBindBufferRange");
    glCopyBufferSubData = (type_glCopyBufferSubData *) pEglGetProcAddress("glCopyBufferSubData");
    glCopyNamedBufferSubData = (type_glCopyNamedBufferSubData *) pEglGetProcAddress("glCopyNamedBufferSubData");
    glUnmapBuffer = (type_glUnmapBuffer *) pEglGetProcAddress("glUnmapBuffer");
    glUnmapNamedBuffer = (type_glUnmapNamedBuffer *) pEglGetProcAddress("glUnmapNamedBuffer");
    glFlushMappedBufferRange = (type_glFlushMappedBufferRange *) pEglGetProcAddress("glFlushMappedBufferRange");
    glFlushMappedNamedBufferRange = (type_glFlushMappedNamedBufferRange *) pEglGetProcAddress("glFlushMappedNamedBufferRange");
    glActiveTexture = (type_glActiveTexture *) pEglGetProcAddress("glActiveTexture");
    glDeleteProgram = (type_glDeleteProgram *) pEglGetProcAddress("glDeleteProgram");
    glDeleteVertexArrays = (type_glDeleteVertexArrays *) pEglGetProcAddress("glDeleteVertexArrays");
    glDeleteShader = (type_glDeleteShader *) pEglGetProcAddress("glDeleteShader");
    glDeleteFramebuffers = (type_glDeleteFramebuffers *) pEglGetProcAddress("glDeleteFramebuffers");
    glDeleteRenderbuffers = (type_glDeleteRenderbuffers *) pEglGetProcAddress("glDeleteRenderbuffers");
    glDrawBuffers = (type_glDrawBuffers *) pEglGetProcAddress("glDrawBuffers");
    glTexImage3D = (type_glTexImage3D *) pEglGetProcAddress("glTexImage3D");
    glTexSubImage3D = (type_glTexSubImage3D *) pEglGetProcAddress("glTexSubImage3D");
    glDrawElementsBaseVertex = (type_glDrawElementsBaseVertex *) pEglGetProcAddress("glDrawElementsBaseVertex");
    glGenerateMipmap = (type_glGenerateMipmap *) pEglGetProcAddress("glGenerateMipmap");
    glGenerateTextureMipmap = (type_glGenerateTextureMipmap *) pEglGetProcAddress("glGenerateTextureMipmap");
    glDetachShader = (type_glDetachShader *) pEglGetProcAddress("glDetachShader");
    glDeleteBuffers = (type_glDeleteBuffers *) pEglGetProcAddress("glDeleteBuffers");
    glUniformMatrix2fv = (type_glUniformMatrix2fv *) pEglGetProcAddress("glUniformMatrix2fv");
    glUniformMatrix3fv = (type_glUniformMatrix3fv *) pEglGetProcAddress("glUniformMatrix3fv");
    glUniformMatrix4fv = (type_glUniformMatrix4fv *) pEglGetProcAddress("glUniformMatrix4fv");
    glGetShaderiv = (type_glGetShaderiv *) pEglGetProcAddress("glGetShaderiv");
    glDrawArraysInstanced = (type_glDrawArraysInstanced *) pEglGetProcAddress("glDrawArraysInstanced");
    glMultiDrawArraysIndirect = (type_glMultiDrawArraysIndirect *) pEglGetProcAddress("glMultiDrawArraysIndirect");
    glMultiDrawElementsIndirect = (type_glMultiDrawElementsIndirect *) pEglGetProcAddress("glMultiDrawElementsIndirect");
    glDrawElementsInstancedBaseInstance = (type_glDrawElementsInstancedBaseInstance *) pEglGetProcAddress("glDrawElementsInstancedBaseInstance");
    glDrawElementsInstanced = (type_glDrawElementsInstanced *) pEglGetProcAddress("glDrawElementsInstanced");
    glProgramParameteri = (type_glProgramParameteri *) pEglGetProcAddress("glProgramParameteri");
    glGetProgramBinary = (type_glGetProgramBinary *) pEglGetProcAddress("glGetProgramBinary");
    glProgramBinary = (type_glProgramBinary *) pEglGetProcAddress("glProgramBinary");
    glTextureParameteri = (type_glTextureParameteri *) pEglGetProcAddress("glTextureParameteri");
    glDebugMessageCallback = (type_glDebugMessageCallback *) pEglGetProcAddress("glDebugMessageCallback");
    glVertexAttribFormat = (type_glVertexAttribFormat *) pEglGetProcAddress("glVertexAttribFormat");
    glVertexArrayAttribFormat = (type_glVertexArrayAttribFormat *) pEglGetProcAddress("glVertexArrayAttribFormat");
    glVertexAttribIFormat = (type_glVertexAttribIFormat *) pEglGetProcAddress("glVertexAttribIFormat");
    glObjectLabel = (type_glObjectLabel *) pEglGetProcAddress("glObjectLabel");
    glObjectPtrLabel = (type_glObjectPtrLabel *) pEglGetProcAddress("glObjectPtrLabel");
    glPushDebugGroup = (type_glPushDebugGroup *) pEglGetProcAddress("glPushDebugGroup");
    glPopDebugGroup = (type_glPopDebugGroup *) pEglGetProcAddress("glPopDebugGroup");

    // Bind optional functions/extensions
    CONSTEXPR const char* optional_nvidia_ext[] = {
        "glMakeBufferResidentNV",
        "glMakeBufferNonResidentNV",
        "glGetBufferParameterui64vNV",
        "glVertexAttribFormatNV",
    };

    OPENGL_HAS_NVIDIA_EXT = true;
    for (int i = 0; i < ARRAY_COUNT(optional_nvidia_ext); ++i) {
        if (!gl_has_extension(optional_nvidia_ext[i])) {
            OPENGL_HAS_NVIDIA_EXT = false;
            break;
        }
    }

    if (OPENGL_HAS_NVIDIA_EXT) {
        glMakeBufferResidentNV = (type_glMakeBufferResidentNV *) pEglGetProcAddress("glMakeBufferResidentNV");
        glMakeBufferNonResidentNV = (type_glMakeBufferNonResidentNV *) pEglGetProcAddress("glMakeBufferNonResidentNV");
        glGetBufferParameterui64vNV = (type_glGetBufferParameterui64vNV *) pEglGetProcAddress("glGetBufferParameterui64vNV");
        glVertexAttribFormatNV = (type_glVertexAttribFormatNV *) pEglGetProcAddress("glVertexAttribFormatNV");
    }
}

inline
void opengl_destroy(Window* const window) NO_EXCEPT
{
    OpenglRenderer* const context = (OpenglRenderer *) window->gpu_api_context;

    // WARNING: No eglTerminate(), it invalidates the display for the whole process
    if (context->egl_display) {
        pEglMakeCurrent(context->egl_display, NULL, NULL, NULL);

        if (context->egl_surface) {
            pEglDestroySurface(context->egl_display, context->egl_surface);
        }

        if (context->egl_context) {
            pEglDestroyContext(context->egl_display, context->egl_context);
        }
    }

    if (context->wl_window) {
        pWlEglWindowDestroy(context->wl_window);
    }

    memset(context, 0, sizeof(*context));

    library_dyn_unload(&_wayland_egl_lib);
    library_dyn_unload(&_egl_lib);
    pEglGetProcAddress = NULL;
}

/**
 * Chooses the config (= pixel format) of the window
 *
 * @param void*         egl_display Display
 * @param unsigned long visual      X11 visual of the window (0 = wayland)
 * @param int32         multisample MSAA samples (0 = none)
 *
 * @return void* EGLConfig (NULL = no config)
 */
static inline
void* opengl_config_choose(void* const egl_display, unsigned long visual, int32 multisample) NO_EXCEPT
{
    const int32 attributes[] = {
        EGL_SURFACE_TYPE, EGL_WINDOW_BIT,
        EGL_RENDERABLE_TYPE, EGL_OPENGL_BIT,
        EGL_RED_SIZE, 8,
        EGL_GREEN_SIZE, 8,
        EGL_BLUE_SIZE, 8,
        // The window framebuffer is used directly as render target if there is no post effect
        EGL_DEPTH_SIZE, 24,
        EGL_STENCIL_SIZE, 8,
        EGL_SAMPLE_BUFFERS, multisample > 0 ? 1 : 0,
        EGL_SAMPLES, multisample,
        EGL_NONE,
    };

    void* configs[128];
    int32 count = 0;
    if (!pEglChooseConfig(egl_display, attributes, configs, ARRAY_COUNT(configs), &count) || count <= 0) {
        LOG_1("[ERROR] eglChooseConfig failed (error %d)", pEglGetError());

        return NULL;
    }

    // X11: the config must match the visual of the window
    // Wayland: a config with alpha would blend the window with the desktop
    void* fallback = NULL;
    for (int32 i = 0; i < count; ++i) {
        int32 config_visual = 0;
        int32 alpha = 0;
        int32 red = 0;
        pEglGetConfigAttrib(egl_display, configs[i], EGL_NATIVE_VISUAL_ID, &config_visual);
        pEglGetConfigAttrib(egl_display, configs[i], EGL_ALPHA_SIZE, &alpha);
        pEglGetConfigAttrib(egl_display, configs[i], EGL_RED_SIZE, &red);

        // The configs are sorted by size (e.g. 10 bit first)
        if (red != 8) {
            continue;
        }

        if (visual ? (unsigned long) config_visual == visual : alpha == 0) {
            return configs[i];
        }

        fallback = fallback ? fallback : configs[i];
    }

    LOG_1("[WARNING] No OpenGL config for the visual of the window");

    return fallback;
}

void opengl_instance_create(Window* const __restrict window, int32 multisample = 0) NO_EXCEPT
{
    LOG_1("[INFO] Load opengl");

    WindowPlatform* const platform_window = window->platform_window;
    OpenglRenderer* const context = (OpenglRenderer *) window->gpu_api_context;
    memset(context, 0, sizeof(*context));

    // The display connection belongs to the application
    if (!display_server_bind(platform_window->display_server)) {
        LOG_1("[ERROR] No window for opengl");

        return;
    }

    // Usually already loaded by render_pre_init()
    if (!pEglGetProcAddress && !gl_extensions_load()) {
        return;
    }

    context->egl_lib = _egl_lib;
    context->wayland_egl_lib = _wayland_egl_lib;

    DisplayServer* const server = _display_server;
    context->display_server = server;
    const bool is_wayland = server->type == DISPLAY_SERVER_TYPE_WAYLAND;
    void* const native_display = is_wayland ? server->wl_display : server->x11_display;

    context->egl_display = pEglGetPlatformDisplay
        ? pEglGetPlatformDisplay(is_wayland ? EGL_PLATFORM_WAYLAND : EGL_PLATFORM_X11, native_display, NULL)
        : pEglGetDisplay(native_display);

    int32 egl_major = 0;
    int32 egl_minor = 0;
    if (!context->egl_display
        || !pEglInitialize(context->egl_display, &egl_major, &egl_minor)
        || !pEglBindApi(EGL_OPENGL_API)
    ) {
        LOG_1("[ERROR] Couldn't initialize EGL (error %d)", pEglGetError());
        context->egl_display = NULL;

        return;
    }

    const unsigned long visual = is_wayland
        ? 0
        : pXVisualIDFromVisual(pXDefaultVisual(server->x11_display, server->x11_screen));

    void* const config = opengl_config_choose(context->egl_display, visual, multisample);
    if (!config) {
        return;
    }

    context->egl_config = config;
    context->egl_context = pEglCreateContext(context->egl_display, config, NULL, _linux_opengl_attribs);
    if (!context->egl_context) {
        LOG_1("[WARNING] 4.6 core context creation failed (error %d), using 4.5", pEglGetError());

        // Only the minor version is different
        int32 attributes[ARRAY_COUNT(_linux_opengl_attribs)];
        memcpy(attributes, _linux_opengl_attribs, sizeof(attributes));
        attributes[3] = 5;
        context->egl_context = pEglCreateContext(context->egl_display, config, NULL, attributes);
    }

    if (!context->egl_context) {
        LOG_1("[ERROR] eglCreateContext failed (error %d)", pEglGetError());

        return;
    }

    uintptr_t native_window = (uintptr_t) platform_window->x11_window;
    if (is_wayland) {
        if (!pWlEglWindowCreate || !pWlEglWindowDestroy || !pWlEglWindowResize) {
            LOG_1("[ERROR] Couldn't load libwayland-egl");

            return;
        }

        context->wl_width = oms_max((int32) window->state_current.client_width, 1);
        context->wl_height = oms_max((int32) window->state_current.client_height, 1);
        context->wl_window = pWlEglWindowCreate(platform_window->wl_surface, context->wl_width, context->wl_height);
        native_window = (uintptr_t) context->wl_window;
    }

    // The window is a sRGB framebuffer (same as WGL_FRAMEBUFFER_SRGB_CAPABLE_ARB on windows)
    const int32 surface_attributes[] = {
        EGL_GL_COLORSPACE, EGL_GL_COLORSPACE_SRGB,
        EGL_NONE,
    };

    context->egl_surface = pEglCreateWindowSurface(context->egl_display, config, native_window, surface_attributes);
    if (!context->egl_surface) {
        LOG_1("[WARNING] No sRGB window surface (error %d), the image will be too dark", pEglGetError());
        context->egl_surface = pEglCreateWindowSurface(context->egl_display, config, native_window, NULL);
    }

    if (!context->egl_surface
        || !pEglMakeCurrent(context->egl_display, context->egl_surface, context->egl_surface, context->egl_context)
    ) {
        LOG_1("[ERROR] Couldn't create the opengl window surface (error %d)", pEglGetError());

        return;
    }

    opengl_init_gl();

    const char* const gl_version = (const char *) glGetString(GL_VERSION);
    const char* const gl_renderer = (const char *) glGetString(GL_RENDERER);
    if (gl_version && gl_renderer) {
        LOG_1("[INFO] Opengl context: %s (%s)", gl_version, gl_renderer);
    }

    pEglSwapInterval(context->egl_display, 0);
    LOG_1("[INFO] Loaded opengl");
}

/**
 * Creates a context for another thread, it shares the textures, buffers + programs with the context of the window
 * (not the vertex arrays + framebuffers)
 *
 * Must be called by the thread of the window context.
 *
 * @param const Window* window Window
 *
 * @return void* Context (NULL = not possible)
 */
inline
void* opengl_shared_context_create(const Window* const window) NO_EXCEPT
{
    const OpenglRenderer* const context = (const OpenglRenderer *) window->gpu_api_context;
    if (!context->egl_context) {
        return NULL;
    }

    // The threads have no surface
    if (!opengl_has_egl_extension(context->egl_display, "EGL_KHR_surfaceless_context")) {
        LOG_1("[WARNING] EGL_KHR_surfaceless_context is not supported");

        return NULL;
    }

    void* shared = pEglCreateContext(context->egl_display, context->egl_config, context->egl_context, _linux_opengl_attribs);
    if (!shared) {
        // Same fallback as opengl_instance_create()
        int32 attributes[ARRAY_COUNT(_linux_opengl_attribs)];
        memcpy(attributes, _linux_opengl_attribs, sizeof(attributes));
        attributes[3] = 5;
        shared = pEglCreateContext(context->egl_display, context->egl_config, context->egl_context, attributes);
    }

    return shared;
}

// Makes a shared context active on the calling thread, it must not render into the window
inline
bool opengl_shared_context_bind(const Window* const window, void* const shared_context) NO_EXCEPT
{
    const OpenglRenderer* const context = (const OpenglRenderer *) window->gpu_api_context;

    // The api is a state of the thread
    return pEglBindApi(EGL_OPENGL_API)
        && pEglMakeCurrent(context->egl_display, NULL, NULL, shared_context);
}

inline
void opengl_shared_context_unbind(const Window* const window) NO_EXCEPT
{
    const OpenglRenderer* const context = (const OpenglRenderer *) window->gpu_api_context;
    pEglMakeCurrent(context->egl_display, NULL, NULL, NULL);
}

// The context must not be active on any thread
inline
void opengl_shared_context_delete(const Window* const window, void* const shared_context) NO_EXCEPT
{
    const OpenglRenderer* const context = (const OpenglRenderer *) window->gpu_api_context;
    pEglDestroyContext(context->egl_display, shared_context);
}

/**
 * Presents the frame
 *
 * @param const Window* window Window
 *
 * @return void
 */
inline
void gpuapi_swap_buffers(const Window* const window) NO_EXCEPT
{
    OpenglRenderer* const context = (OpenglRenderer *) window->gpu_api_context;
    if (context->wl_window && _display_server->wl_vsync) {
        wl_window_frame_sync((const WindowPlatform *) window->platform_window);
    }

    pEglSwapBuffers(context->egl_display, context->egl_surface);

    // Wayland: size of the next frame (X11 resizes the buffers itself)
    const int32 width = window->state_current.client_width;
    const int32 height = window->state_current.client_height;
    if (context->wl_window
        && width > 0 && height > 0
        && (width != context->wl_width || height != context->wl_height)
    ) {
        context->wl_width = width;
        context->wl_height = height;
        pWlEglWindowResize(context->wl_window, width, height, 0, 0);
    }
}

/**
 * Sets the vertical synchronization of the current context
 *
 * Wayland: the driver would block as long as the window is hidden -> gpuapi_swap_buffers() waits (WaylandFrame.h)
 *
 * @param int32 interval 0 = off, 1 = every vertical blank
 *
 * @return void
 */
inline
void opengl_swap_interval_set(int32 interval) NO_EXCEPT
{
    if (_display_server->type == DISPLAY_SERVER_TYPE_WAYLAND) {
        _display_server->wl_vsync = interval != 0;
        interval = 0;
    }

    pEglSwapInterval(pEglGetCurrentDisplay(), interval);
}

#endif
