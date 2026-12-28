/**
 * @copyright Jingga
 * @license   OMS License 2.0
 * @link      https://jingga.app
 */
#pragma once
#ifndef COMS_GPUAPI_OPENGL_WIN32_H
#define COMS_GPUAPI_OPENGL_WIN32_H

#include <windows.h>
#include "../../system/Window.h"
#include "../../stdlib/Stdlib.h"
#include "../../log/Log.h"
#include "OpenglDefines.h"

#pragma comment(lib, "OpenGL32.Lib")

typedef ptrdiff_t GLsizeiptr;
typedef ptrdiff_t GLintptr;

extern "C" {
    WINGDIAPI void APIENTRY glAccum (GLenum op, GLfloat value);
    WINGDIAPI void APIENTRY glAlphaFunc (GLenum func, GLclampf ref);
    WINGDIAPI GLboolean APIENTRY glAreTexturesResident (GLsizei n, const GLuint* textures, GLboolean *residences);
    WINGDIAPI void APIENTRY glArrayElement (GLint i);
    WINGDIAPI void APIENTRY glBegin (GLenum mode);
    WINGDIAPI void APIENTRY glBindTexture (GLenum target, GLuint texture);
    WINGDIAPI void APIENTRY glBitmap (GLsizei width, GLsizei height, GLfloat xorig, GLfloat yorig, GLfloat xmove, GLfloat ymove, const GLubyte *bitmap);
    WINGDIAPI void APIENTRY glBlendFunc (GLenum sfactor, GLenum dfactor);
    WINGDIAPI void APIENTRY glCallList (GLuint list);
    WINGDIAPI void APIENTRY glCallLists (GLsizei n, GLenum type, const GLvoid *lists);
    WINGDIAPI void APIENTRY glClear (GLbitfield mask);
    WINGDIAPI void APIENTRY glClearAccum (GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha);
    WINGDIAPI void APIENTRY glClearColor (GLclampf red, GLclampf green, GLclampf blue, GLclampf alpha);
    WINGDIAPI void APIENTRY glClearDepth (GLclampd depth);
    WINGDIAPI void APIENTRY glClearIndex (GLfloat c);
    WINGDIAPI void APIENTRY glClearStencil (GLint s);
    WINGDIAPI void APIENTRY glClipPlane (GLenum plane, const GLdouble *equation);
    WINGDIAPI void APIENTRY glColor3b (GLbyte red, GLbyte green, GLbyte blue);
    WINGDIAPI void APIENTRY glColor3bv (const GLbyte *v);
    WINGDIAPI void APIENTRY glColor3d (GLdouble red, GLdouble green, GLdouble blue);
    WINGDIAPI void APIENTRY glColor3dv (const GLdouble *v);
    WINGDIAPI void APIENTRY glColor3f (GLfloat red, GLfloat green, GLfloat blue);
    WINGDIAPI void APIENTRY glColor3fv (const GLfloat *v);
    WINGDIAPI void APIENTRY glColor3i (GLint red, GLint green, GLint blue);
    WINGDIAPI void APIENTRY glColor3iv (const GLint *v);
    WINGDIAPI void APIENTRY glColor3s (GLshort red, GLshort green, GLshort blue);
    WINGDIAPI void APIENTRY glColor3sv (const GLshort *v);
    WINGDIAPI void APIENTRY glColor3ub (GLubyte red, GLubyte green, GLubyte blue);
    WINGDIAPI void APIENTRY glColor3ubv (const GLubyte *v);
    WINGDIAPI void APIENTRY glColor3ui (GLuint red, GLuint green, GLuint blue);
    WINGDIAPI void APIENTRY glColor3uiv (const GLuint* v);
    WINGDIAPI void APIENTRY glColor3us (GLushort red, GLushort green, GLushort blue);
    WINGDIAPI void APIENTRY glColor3usv (const GLushort *v);
    WINGDIAPI void APIENTRY glColor4b (GLbyte red, GLbyte green, GLbyte blue, GLbyte alpha);
    WINGDIAPI void APIENTRY glColor4bv (const GLbyte *v);
    WINGDIAPI void APIENTRY glColor4d (GLdouble red, GLdouble green, GLdouble blue, GLdouble alpha);
    WINGDIAPI void APIENTRY glColor4dv (const GLdouble *v);
    WINGDIAPI void APIENTRY glColor4f (GLfloat red, GLfloat green, GLfloat blue, GLfloat alpha);
    WINGDIAPI void APIENTRY glColor4fv (const GLfloat *v);
    WINGDIAPI void APIENTRY glColor4i (GLint red, GLint green, GLint blue, GLint alpha);
    WINGDIAPI void APIENTRY glColor4iv (const GLint *v);
    WINGDIAPI void APIENTRY glColor4s (GLshort red, GLshort green, GLshort blue, GLshort alpha);
    WINGDIAPI void APIENTRY glColor4sv (const GLshort *v);
    WINGDIAPI void APIENTRY glColor4ub (GLubyte red, GLubyte green, GLubyte blue, GLubyte alpha);
    WINGDIAPI void APIENTRY glColor4ubv (const GLubyte *v);
    WINGDIAPI void APIENTRY glColor4ui (GLuint red, GLuint green, GLuint blue, GLuint alpha);
    WINGDIAPI void APIENTRY glColor4uiv (const GLuint* v);
    WINGDIAPI void APIENTRY glColor4us (GLushort red, GLushort green, GLushort blue, GLushort alpha);
    WINGDIAPI void APIENTRY glColor4usv (const GLushort *v);
    WINGDIAPI void APIENTRY glColorMask (GLboolean red, GLboolean green, GLboolean blue, GLboolean alpha);
    WINGDIAPI void APIENTRY glColorMaterial (GLenum face, GLenum mode);
    WINGDIAPI void APIENTRY glColorPointer (GLint size, GLenum type, GLsizei stride, const GLvoid *pointer);
    WINGDIAPI void APIENTRY glCopyPixels (GLint x, GLint y, GLsizei width, GLsizei height, GLenum type);
    WINGDIAPI void APIENTRY glCopyTexImage1D (GLenum target, GLint level, GLenum internalFormat, GLint x, GLint y, GLsizei width, GLint border);
    WINGDIAPI void APIENTRY glCopyTexImage2D (GLenum target, GLint level, GLenum internalFormat, GLint x, GLint y, GLsizei width, GLsizei height, GLint border);
    WINGDIAPI void APIENTRY glCopyTexSubImage1D (GLenum target, GLint level, GLint xoffset, GLint x, GLint y, GLsizei width);
    WINGDIAPI void APIENTRY glCopyTexSubImage2D (GLenum target, GLint level, GLint xoffset, GLint yoffset, GLint x, GLint y, GLsizei width, GLsizei height);
    WINGDIAPI void APIENTRY glCullFace (GLenum mode);
    WINGDIAPI void APIENTRY glDeleteLists (GLuint list, GLsizei range);
    WINGDIAPI void APIENTRY glDeleteTextures (GLsizei n, const GLuint* textures);
    WINGDIAPI void APIENTRY glDepthFunc (GLenum func);
    WINGDIAPI void APIENTRY glDepthMask (GLboolean flag);
    WINGDIAPI void APIENTRY glDepthRange (GLclampd zNear, GLclampd zFar);
    WINGDIAPI void APIENTRY glDisable (GLenum cap);
    WINGDIAPI void APIENTRY glDisableClientState (GLenum array);
    WINGDIAPI void APIENTRY glDrawArrays (GLenum mode, GLint first, GLsizei count);
    WINGDIAPI void APIENTRY glDrawBuffer (GLenum mode);
    WINGDIAPI void APIENTRY glDrawElements (GLenum mode, GLsizei count, GLenum type, const GLvoid *indices);
    WINGDIAPI void APIENTRY glDrawPixels (GLsizei width, GLsizei height, GLenum format, GLenum type, const GLvoid *pixels);
    WINGDIAPI void APIENTRY glEdgeFlag (GLboolean flag);
    WINGDIAPI void APIENTRY glEdgeFlagPointer (GLsizei stride, const GLvoid *pointer);
    WINGDIAPI void APIENTRY glEdgeFlagv (const GLboolean *flag);
    WINGDIAPI void APIENTRY glEnable (GLenum cap);
    WINGDIAPI void APIENTRY glEnableClientState (GLenum array);
    WINGDIAPI void APIENTRY glEnd (void);
    WINGDIAPI void APIENTRY glEndList (void);
    WINGDIAPI void APIENTRY glEvalCoord1d (GLdouble u);
    WINGDIAPI void APIENTRY glEvalCoord1dv (const GLdouble *u);
    WINGDIAPI void APIENTRY glEvalCoord1f (GLfloat u);
    WINGDIAPI void APIENTRY glEvalCoord1fv (const GLfloat *u);
    WINGDIAPI void APIENTRY glEvalCoord2d (GLdouble u, GLdouble v);
    WINGDIAPI void APIENTRY glEvalCoord2dv (const GLdouble *u);
    WINGDIAPI void APIENTRY glEvalCoord2f (GLfloat u, GLfloat v);
    WINGDIAPI void APIENTRY glEvalCoord2fv (const GLfloat *u);
    WINGDIAPI void APIENTRY glEvalMesh1 (GLenum mode, GLint i1, GLint i2);
    WINGDIAPI void APIENTRY glEvalMesh2 (GLenum mode, GLint i1, GLint i2, GLint j1, GLint j2);
    WINGDIAPI void APIENTRY glEvalPoint1 (GLint i);
    WINGDIAPI void APIENTRY glEvalPoint2 (GLint i, GLint j);
    WINGDIAPI void APIENTRY glFeedbackBuffer (GLsizei size, GLenum type, GLfloat *buffer);
    WINGDIAPI void APIENTRY glFinish (void);
    WINGDIAPI void APIENTRY glFlush (void);
    WINGDIAPI void APIENTRY glFogf (GLenum pname, GLfloat param);
    WINGDIAPI void APIENTRY glFogfv (GLenum pname, const GLfloat *params);
    WINGDIAPI void APIENTRY glFogi (GLenum pname, GLint param);
    WINGDIAPI void APIENTRY glFogiv (GLenum pname, const GLint *params);
    WINGDIAPI void APIENTRY glFrontFace (GLenum mode);
    WINGDIAPI void APIENTRY glFrustum (GLdouble left, GLdouble right, GLdouble bottom, GLdouble top, GLdouble zNear, GLdouble zFar);
    WINGDIAPI GLuint APIENTRY glGenLists (GLsizei range);
    WINGDIAPI void APIENTRY glGenTextures (GLsizei n, GLuint* textures);
    WINGDIAPI void APIENTRY glGetBooleanv (GLenum pname, GLboolean *params);
    WINGDIAPI void APIENTRY glGetClipPlane (GLenum plane, GLdouble *equation);
    WINGDIAPI void APIENTRY glGetDoublev (GLenum pname, GLdouble *params);
    WINGDIAPI GLenum APIENTRY glGetError (void);
    WINGDIAPI void APIENTRY glGetFloatv (GLenum pname, GLfloat *params);
    WINGDIAPI void APIENTRY glGetIntegerv (GLenum pname, GLint *params);
    WINGDIAPI void APIENTRY glGetLightfv (GLenum light, GLenum pname, GLfloat *params);
    WINGDIAPI void APIENTRY glGetLightiv (GLenum light, GLenum pname, GLint *params);
    WINGDIAPI void APIENTRY glGetMapdv (GLenum target, GLenum query, GLdouble *v);
    WINGDIAPI void APIENTRY glGetMapfv (GLenum target, GLenum query, GLfloat *v);
    WINGDIAPI void APIENTRY glGetMapiv (GLenum target, GLenum query, GLint *v);
    WINGDIAPI void APIENTRY glGetMaterialfv (GLenum face, GLenum pname, GLfloat *params);
    WINGDIAPI void APIENTRY glGetMaterialiv (GLenum face, GLenum pname, GLint *params);
    WINGDIAPI void APIENTRY glGetPixelMapfv (GLenum map, GLfloat* values);
    WINGDIAPI void APIENTRY glGetPixelMapuiv (GLenum map, GLuint* values);
    WINGDIAPI void APIENTRY glGetPixelMapusv (GLenum map, GLushort *values);
    WINGDIAPI void APIENTRY glGetPointerv (GLenum pname, GLvoid* *params);
    WINGDIAPI void APIENTRY glGetPolygonStipple (GLubyte *mask);
    WINGDIAPI const GLubyte * APIENTRY glGetString (GLenum name);
    WINGDIAPI void APIENTRY glGetTexEnvfv (GLenum target, GLenum pname, GLfloat *params);
    WINGDIAPI void APIENTRY glGetTexEnviv (GLenum target, GLenum pname, GLint *params);
    WINGDIAPI void APIENTRY glGetTexGendv (GLenum coord, GLenum pname, GLdouble *params);
    WINGDIAPI void APIENTRY glGetTexGenfv (GLenum coord, GLenum pname, GLfloat *params);
    WINGDIAPI void APIENTRY glGetTexGeniv (GLenum coord, GLenum pname, GLint *params);
    WINGDIAPI void APIENTRY glGetTexImage (GLenum target, GLint level, GLenum format, GLenum type, GLvoid *pixels);
    WINGDIAPI void APIENTRY glGetTexLevelParameterfv (GLenum target, GLint level, GLenum pname, GLfloat *params);
    WINGDIAPI void APIENTRY glGetTexLevelParameteriv (GLenum target, GLint level, GLenum pname, GLint *params);
    WINGDIAPI void APIENTRY glGetTexParameterfv (GLenum target, GLenum pname, GLfloat *params);
    WINGDIAPI void APIENTRY glGetTexParameteriv (GLenum target, GLenum pname, GLint *params);
    WINGDIAPI void APIENTRY glHint (GLenum target, GLenum mode);
    WINGDIAPI void APIENTRY glIndexMask (GLuint mask);
    WINGDIAPI void APIENTRY glIndexPointer (GLenum type, GLsizei stride, const GLvoid *pointer);
    WINGDIAPI void APIENTRY glIndexd (GLdouble c);
    WINGDIAPI void APIENTRY glIndexdv (const GLdouble *c);
    WINGDIAPI void APIENTRY glIndexf (GLfloat c);
    WINGDIAPI void APIENTRY glIndexfv (const GLfloat *c);
    WINGDIAPI void APIENTRY glIndexi (GLint c);
    WINGDIAPI void APIENTRY glIndexiv (const GLint *c);
    WINGDIAPI void APIENTRY glIndexs (GLshort c);
    WINGDIAPI void APIENTRY glIndexsv (const GLshort *c);
    WINGDIAPI void APIENTRY glIndexub (GLubyte c);
    WINGDIAPI void APIENTRY glIndexubv (const GLubyte *c);
    WINGDIAPI void APIENTRY glInitNames (void);
    WINGDIAPI void APIENTRY glInterleavedArrays (GLenum format, GLsizei stride, const GLvoid *pointer);
    WINGDIAPI GLboolean APIENTRY glIsEnabled (GLenum cap);
    WINGDIAPI GLboolean APIENTRY glIsList (GLuint list);
    WINGDIAPI GLboolean APIENTRY glIsTexture (GLuint texture);
    WINGDIAPI void APIENTRY glLightModelf (GLenum pname, GLfloat param);
    WINGDIAPI void APIENTRY glLightModelfv (GLenum pname, const GLfloat *params);
    WINGDIAPI void APIENTRY glLightModeli (GLenum pname, GLint param);
    WINGDIAPI void APIENTRY glLightModeliv (GLenum pname, const GLint *params);
    WINGDIAPI void APIENTRY glLightf (GLenum light, GLenum pname, GLfloat param);
    WINGDIAPI void APIENTRY glLightfv (GLenum light, GLenum pname, const GLfloat *params);
    WINGDIAPI void APIENTRY glLighti (GLenum light, GLenum pname, GLint param);
    WINGDIAPI void APIENTRY glLightiv (GLenum light, GLenum pname, const GLint *params);
    WINGDIAPI void APIENTRY glLineStipple (GLint factor, GLushort pattern);
    WINGDIAPI void APIENTRY glLineWidth (GLfloat width);
    WINGDIAPI void APIENTRY glListBase (GLuint base);
    WINGDIAPI void APIENTRY glLoadIdentity (void);
    WINGDIAPI void APIENTRY glLoadMatrixd (const GLdouble *m);
    WINGDIAPI void APIENTRY glLoadMatrixf (const GLfloat *m);
    WINGDIAPI void APIENTRY glLoadName (GLuint name);
    WINGDIAPI void APIENTRY glLogicOp (GLenum opcode);
    WINGDIAPI void APIENTRY glMap1d (GLenum target, GLdouble u1, GLdouble u2, GLint stride, GLint order, const GLdouble *points);
    WINGDIAPI void APIENTRY glMap1f (GLenum target, GLfloat u1, GLfloat u2, GLint stride, GLint order, const GLfloat *points);
    WINGDIAPI void APIENTRY glMap2d (GLenum target, GLdouble u1, GLdouble u2, GLint ustride, GLint uorder, GLdouble v1, GLdouble v2, GLint vstride, GLint vorder, const GLdouble *points);
    WINGDIAPI void APIENTRY glMap2f (GLenum target, GLfloat u1, GLfloat u2, GLint ustride, GLint uorder, GLfloat v1, GLfloat v2, GLint vstride, GLint vorder, const GLfloat *points);
    WINGDIAPI void APIENTRY glMapGrid1d (GLint un, GLdouble u1, GLdouble u2);
    WINGDIAPI void APIENTRY glMapGrid1f (GLint un, GLfloat u1, GLfloat u2);
    WINGDIAPI void APIENTRY glMapGrid2d (GLint un, GLdouble u1, GLdouble u2, GLint vn, GLdouble v1, GLdouble v2);
    WINGDIAPI void APIENTRY glMapGrid2f (GLint un, GLfloat u1, GLfloat u2, GLint vn, GLfloat v1, GLfloat v2);
    WINGDIAPI void APIENTRY glMaterialf (GLenum face, GLenum pname, GLfloat param);
    WINGDIAPI void APIENTRY glMaterialfv (GLenum face, GLenum pname, const GLfloat *params);
    WINGDIAPI void APIENTRY glMateriali (GLenum face, GLenum pname, GLint param);
    WINGDIAPI void APIENTRY glMaterialiv (GLenum face, GLenum pname, const GLint *params);
    WINGDIAPI void APIENTRY glMatrixMode (GLenum mode);
    WINGDIAPI void APIENTRY glMultMatrixd (const GLdouble *m);
    WINGDIAPI void APIENTRY glMultMatrixf (const GLfloat *m);
    WINGDIAPI void APIENTRY glNewList (GLuint list, GLenum mode);
    WINGDIAPI void APIENTRY glNormal3b (GLbyte nx, GLbyte ny, GLbyte nz);
    WINGDIAPI void APIENTRY glNormal3bv (const GLbyte *v);
    WINGDIAPI void APIENTRY glNormal3d (GLdouble nx, GLdouble ny, GLdouble nz);
    WINGDIAPI void APIENTRY glNormal3dv (const GLdouble *v);
    WINGDIAPI void APIENTRY glNormal3f (GLfloat nx, GLfloat ny, GLfloat nz);
    WINGDIAPI void APIENTRY glNormal3fv (const GLfloat *v);
    WINGDIAPI void APIENTRY glNormal3i (GLint nx, GLint ny, GLint nz);
    WINGDIAPI void APIENTRY glNormal3iv (const GLint *v);
    WINGDIAPI void APIENTRY glNormal3s (GLshort nx, GLshort ny, GLshort nz);
    WINGDIAPI void APIENTRY glNormal3sv (const GLshort *v);
    WINGDIAPI void APIENTRY glNormalPointer (GLenum type, GLsizei stride, const GLvoid *pointer);
    WINGDIAPI void APIENTRY glOrtho (GLdouble left, GLdouble right, GLdouble bottom, GLdouble top, GLdouble zNear, GLdouble zFar);
    WINGDIAPI void APIENTRY glPassThrough (GLfloat token);
    WINGDIAPI void APIENTRY glPixelMapfv (GLenum map, GLsizei mapsize, const GLfloat* values);
    WINGDIAPI void APIENTRY glPixelMapuiv (GLenum map, GLsizei mapsize, const GLuint* values);
    WINGDIAPI void APIENTRY glPixelMapusv (GLenum map, GLsizei mapsize, const GLushort *values);
    WINGDIAPI void APIENTRY glPixelStoref (GLenum pname, GLfloat param);
    WINGDIAPI void APIENTRY glPixelStorei (GLenum pname, GLint param);
    WINGDIAPI void APIENTRY glPixelTransferf (GLenum pname, GLfloat param);
    WINGDIAPI void APIENTRY glPixelTransferi (GLenum pname, GLint param);
    WINGDIAPI void APIENTRY glPixelZoom (GLfloat xfactor, GLfloat yfactor);
    WINGDIAPI void APIENTRY glPointSize (GLfloat size);
    WINGDIAPI void APIENTRY glPolygonMode (GLenum face, GLenum mode);
    WINGDIAPI void APIENTRY glPolygonOffset (GLfloat factor, GLfloat units);
    WINGDIAPI void APIENTRY glPolygonStipple (const GLubyte *mask);
    WINGDIAPI void APIENTRY glPopAttrib (void);
    WINGDIAPI void APIENTRY glPopClientAttrib (void);
    WINGDIAPI void APIENTRY glPopMatrix (void);
    WINGDIAPI void APIENTRY glPopName (void);
    WINGDIAPI void APIENTRY glPrioritizeTextures (GLsizei n, const GLuint* textures, const GLclampf *priorities);
    WINGDIAPI void APIENTRY glPushAttrib (GLbitfield mask);
    WINGDIAPI void APIENTRY glPushClientAttrib (GLbitfield mask);
    WINGDIAPI void APIENTRY glPushMatrix (void);
    WINGDIAPI void APIENTRY glPushName (GLuint name);
    WINGDIAPI void APIENTRY glRasterPos2d (GLdouble x, GLdouble y);
    WINGDIAPI void APIENTRY glRasterPos2dv (const GLdouble *v);
    WINGDIAPI void APIENTRY glRasterPos2f (GLfloat x, GLfloat y);
    WINGDIAPI void APIENTRY glRasterPos2fv (const GLfloat *v);
    WINGDIAPI void APIENTRY glRasterPos2i (GLint x, GLint y);
    WINGDIAPI void APIENTRY glRasterPos2iv (const GLint *v);
    WINGDIAPI void APIENTRY glRasterPos2s (GLshort x, GLshort y);
    WINGDIAPI void APIENTRY glRasterPos2sv (const GLshort *v);
    WINGDIAPI void APIENTRY glRasterPos3d (GLdouble x, GLdouble y, GLdouble z);
    WINGDIAPI void APIENTRY glRasterPos3dv (const GLdouble *v);
    WINGDIAPI void APIENTRY glRasterPos3f (GLfloat x, GLfloat y, GLfloat z);
    WINGDIAPI void APIENTRY glRasterPos3fv (const GLfloat *v);
    WINGDIAPI void APIENTRY glRasterPos3i (GLint x, GLint y, GLint z);
    WINGDIAPI void APIENTRY glRasterPos3iv (const GLint *v);
    WINGDIAPI void APIENTRY glRasterPos3s (GLshort x, GLshort y, GLshort z);
    WINGDIAPI void APIENTRY glRasterPos3sv (const GLshort *v);
    WINGDIAPI void APIENTRY glRasterPos4d (GLdouble x, GLdouble y, GLdouble z, GLdouble w);
    WINGDIAPI void APIENTRY glRasterPos4dv (const GLdouble *v);
    WINGDIAPI void APIENTRY glRasterPos4f (GLfloat x, GLfloat y, GLfloat z, GLfloat w);
    WINGDIAPI void APIENTRY glRasterPos4fv (const GLfloat *v);
    WINGDIAPI void APIENTRY glRasterPos4i (GLint x, GLint y, GLint z, GLint w);
    WINGDIAPI void APIENTRY glRasterPos4iv (const GLint *v);
    WINGDIAPI void APIENTRY glRasterPos4s (GLshort x, GLshort y, GLshort z, GLshort w);
    WINGDIAPI void APIENTRY glRasterPos4sv (const GLshort *v);
    WINGDIAPI void APIENTRY glReadBuffer (GLenum mode);
    WINGDIAPI void APIENTRY glReadPixels (GLint x, GLint y, GLsizei width, GLsizei height, GLenum format, GLenum type, GLvoid *pixels);
    WINGDIAPI void APIENTRY glRectd (GLdouble x1, GLdouble y1, GLdouble x2, GLdouble y2);
    WINGDIAPI void APIENTRY glRectdv (const GLdouble *v1, const GLdouble *v2);
    WINGDIAPI void APIENTRY glRectf (GLfloat x1, GLfloat y1, GLfloat x2, GLfloat y2);
    WINGDIAPI void APIENTRY glRectfv (const GLfloat *v1, const GLfloat *v2);
    WINGDIAPI void APIENTRY glRecti (GLint x1, GLint y1, GLint x2, GLint y2);
    WINGDIAPI void APIENTRY glRectiv (const GLint *v1, const GLint *v2);
    WINGDIAPI void APIENTRY glRects (GLshort x1, GLshort y1, GLshort x2, GLshort y2);
    WINGDIAPI void APIENTRY glRectsv (const GLshort *v1, const GLshort *v2);
    WINGDIAPI GLint APIENTRY glRenderMode (GLenum mode);
    WINGDIAPI void APIENTRY glRotated (GLdouble angle, GLdouble x, GLdouble y, GLdouble z);
    WINGDIAPI void APIENTRY glRotatef (GLfloat angle, GLfloat x, GLfloat y, GLfloat z);
    WINGDIAPI void APIENTRY glScaled (GLdouble x, GLdouble y, GLdouble z);
    WINGDIAPI void APIENTRY glScalef (GLfloat x, GLfloat y, GLfloat z);
    WINGDIAPI void APIENTRY glScissor (GLint x, GLint y, GLsizei width, GLsizei height);
    WINGDIAPI void APIENTRY glSelectBuffer (GLsizei size, GLuint* buffer);
    WINGDIAPI void APIENTRY glShadeModel (GLenum mode);
    WINGDIAPI void APIENTRY glStencilFunc (GLenum func, GLint ref, GLuint mask);
    WINGDIAPI void APIENTRY glStencilMask (GLuint mask);
    WINGDIAPI void APIENTRY glStencilOp (GLenum fail, GLenum zfail, GLenum zpass);
    WINGDIAPI void APIENTRY glTexCoord1d (GLdouble s);
    WINGDIAPI void APIENTRY glTexCoord1dv (const GLdouble *v);
    WINGDIAPI void APIENTRY glTexCoord1f (GLfloat s);
    WINGDIAPI void APIENTRY glTexCoord1fv (const GLfloat *v);
    WINGDIAPI void APIENTRY glTexCoord1i (GLint s);
    WINGDIAPI void APIENTRY glTexCoord1iv (const GLint *v);
    WINGDIAPI void APIENTRY glTexCoord1s (GLshort s);
    WINGDIAPI void APIENTRY glTexCoord1sv (const GLshort *v);
    WINGDIAPI void APIENTRY glTexCoord2d (GLdouble s, GLdouble t);
    WINGDIAPI void APIENTRY glTexCoord2dv (const GLdouble *v);
    WINGDIAPI void APIENTRY glTexCoord2f (GLfloat s, GLfloat t);
    WINGDIAPI void APIENTRY glTexCoord2fv (const GLfloat *v);
    WINGDIAPI void APIENTRY glTexCoord2i (GLint s, GLint t);
    WINGDIAPI void APIENTRY glTexCoord2iv (const GLint *v);
    WINGDIAPI void APIENTRY glTexCoord2s (GLshort s, GLshort t);
    WINGDIAPI void APIENTRY glTexCoord2sv (const GLshort *v);
    WINGDIAPI void APIENTRY glTexCoord3d (GLdouble s, GLdouble t, GLdouble r);
    WINGDIAPI void APIENTRY glTexCoord3dv (const GLdouble *v);
    WINGDIAPI void APIENTRY glTexCoord3f (GLfloat s, GLfloat t, GLfloat r);
    WINGDIAPI void APIENTRY glTexCoord3fv (const GLfloat *v);
    WINGDIAPI void APIENTRY glTexCoord3i (GLint s, GLint t, GLint r);
    WINGDIAPI void APIENTRY glTexCoord3iv (const GLint *v);
    WINGDIAPI void APIENTRY glTexCoord3s (GLshort s, GLshort t, GLshort r);
    WINGDIAPI void APIENTRY glTexCoord3sv (const GLshort *v);
    WINGDIAPI void APIENTRY glTexCoord4d (GLdouble s, GLdouble t, GLdouble r, GLdouble q);
    WINGDIAPI void APIENTRY glTexCoord4dv (const GLdouble *v);
    WINGDIAPI void APIENTRY glTexCoord4f (GLfloat s, GLfloat t, GLfloat r, GLfloat q);
    WINGDIAPI void APIENTRY glTexCoord4fv (const GLfloat *v);
    WINGDIAPI void APIENTRY glTexCoord4i (GLint s, GLint t, GLint r, GLint q);
    WINGDIAPI void APIENTRY glTexCoord4iv (const GLint *v);
    WINGDIAPI void APIENTRY glTexCoord4s (GLshort s, GLshort t, GLshort r, GLshort q);
    WINGDIAPI void APIENTRY glTexCoord4sv (const GLshort *v);
    WINGDIAPI void APIENTRY glTexCoordPointer (GLint size, GLenum type, GLsizei stride, const GLvoid *pointer);
    WINGDIAPI void APIENTRY glTexEnvf (GLenum target, GLenum pname, GLfloat param);
    WINGDIAPI void APIENTRY glTexEnvfv (GLenum target, GLenum pname, const GLfloat *params);
    WINGDIAPI void APIENTRY glTexEnvi (GLenum target, GLenum pname, GLint param);
    WINGDIAPI void APIENTRY glTexEnviv (GLenum target, GLenum pname, const GLint *params);
    WINGDIAPI void APIENTRY glTexGend (GLenum coord, GLenum pname, GLdouble param);
    WINGDIAPI void APIENTRY glTexGendv (GLenum coord, GLenum pname, const GLdouble *params);
    WINGDIAPI void APIENTRY glTexGenf (GLenum coord, GLenum pname, GLfloat param);
    WINGDIAPI void APIENTRY glTexGenfv (GLenum coord, GLenum pname, const GLfloat *params);
    WINGDIAPI void APIENTRY glTexGeni (GLenum coord, GLenum pname, GLint param);
    WINGDIAPI void APIENTRY glTexGeniv (GLenum coord, GLenum pname, const GLint *params);
    WINGDIAPI void APIENTRY glTexImage1D (GLenum target, GLint level, GLint internalformat, GLsizei width, GLint border, GLenum format, GLenum type, const GLvoid *pixels);
    WINGDIAPI void APIENTRY glTexImage2D (GLenum target, GLint level, GLint internalformat, GLsizei width, GLsizei height, GLint border, GLenum format, GLenum type, const GLvoid *pixels);
    WINGDIAPI void APIENTRY glTexParameterf (GLenum target, GLenum pname, GLfloat param);
    WINGDIAPI void APIENTRY glTexParameterfv (GLenum target, GLenum pname, const GLfloat *params);
    WINGDIAPI void APIENTRY glTexParameteri (GLenum target, GLenum pname, GLint param);
    WINGDIAPI void APIENTRY glTexParameteriv (GLenum target, GLenum pname, const GLint *params);
    WINGDIAPI void APIENTRY glTexSubImage1D (GLenum target, GLint level, GLint xoffset, GLsizei width, GLenum format, GLenum type, const GLvoid *pixels);
    WINGDIAPI void APIENTRY glTexSubImage2D (GLenum target, GLint level, GLint xoffset, GLint yoffset, GLsizei width, GLsizei height, GLenum format, GLenum type, const GLvoid *pixels);
    WINGDIAPI void APIENTRY glTranslated (GLdouble x, GLdouble y, GLdouble z);
    WINGDIAPI void APIENTRY glTranslatef (GLfloat x, GLfloat y, GLfloat z);
    WINGDIAPI void APIENTRY glVertex2d (GLdouble x, GLdouble y);
    WINGDIAPI void APIENTRY glVertex2dv (const GLdouble *v);
    WINGDIAPI void APIENTRY glVertex2f (GLfloat x, GLfloat y);
    WINGDIAPI void APIENTRY glVertex2fv (const GLfloat *v);
    WINGDIAPI void APIENTRY glVertex2i (GLint x, GLint y);
    WINGDIAPI void APIENTRY glVertex2iv (const GLint *v);
    WINGDIAPI void APIENTRY glVertex2s (GLshort x, GLshort y);
    WINGDIAPI void APIENTRY glVertex2sv (const GLshort *v);
    WINGDIAPI void APIENTRY glVertex3d (GLdouble x, GLdouble y, GLdouble z);
    WINGDIAPI void APIENTRY glVertex3dv (const GLdouble *v);
    WINGDIAPI void APIENTRY glVertex3f (GLfloat x, GLfloat y, GLfloat z);
    WINGDIAPI void APIENTRY glVertex3fv (const GLfloat *v);
    WINGDIAPI void APIENTRY glVertex3i (GLint x, GLint y, GLint z);
    WINGDIAPI void APIENTRY glVertex3iv (const GLint *v);
    WINGDIAPI void APIENTRY glVertex3s (GLshort x, GLshort y, GLshort z);
    WINGDIAPI void APIENTRY glVertex3sv (const GLshort *v);
    WINGDIAPI void APIENTRY glVertex4d (GLdouble x, GLdouble y, GLdouble z, GLdouble w);
    WINGDIAPI void APIENTRY glVertex4dv (const GLdouble *v);
    WINGDIAPI void APIENTRY glVertex4f (GLfloat x, GLfloat y, GLfloat z, GLfloat w);
    WINGDIAPI void APIENTRY glVertex4fv (const GLfloat *v);
    WINGDIAPI void APIENTRY glVertex4i (GLint x, GLint y, GLint z, GLint w);
    WINGDIAPI void APIENTRY glVertex4iv (const GLint *v);
    WINGDIAPI void APIENTRY glVertex4s (GLshort x, GLshort y, GLshort z, GLshort w);
    WINGDIAPI void APIENTRY glVertex4sv (const GLshort *v);
    WINGDIAPI void APIENTRY glVertexPointer (GLint size, GLenum type, GLsizei stride, const GLvoid *pointer);
    WINGDIAPI void APIENTRY glViewport (GLint x, GLint y, GLsizei width, GLsizei height);
}

#if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
    #define GL_FUNC_DEFINE(ret, name, params)          \
        typedef ret WINAPI type_##name params;  \
        static type_##name* name;               \
        static_assert(__COUNTER__ >= 0)
#else
    #define GL_FUNC_DEFINE(ret, name, params)          \
        typedef ret WINAPI type_##name params;  \
        static type_##name* name
#endif

#if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
    static const int _GL_FUNC_START = __COUNTER__;
#endif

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
typedef void WINAPI gl_debug_callback(GLenum source, GLenum type, GLuint id, GLenum severity, GLsizei length, const GLchar* message, const void* userParam);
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

GL_FUNC_DEFINE(HGLRC, wglCreateContextAttribsARB, (HDC hDC, HGLRC hShareContext, const int *attribList));
GL_FUNC_DEFINE(BOOL, wglGetPixelFormatAttribivARB, (HDC hdc, int iPixelFormat, int iLayerPlane, UINT nAttributes, const int *piAttributes, int *piValues));
GL_FUNC_DEFINE(BOOL, wglGetPixelFormatAttribfvARB, (HDC hdc, int iPixelFormat, int iLayerPlane, UINT nAttributes, const int *piAttributes, FLOAT *pfValues));
GL_FUNC_DEFINE(BOOL, wglChoosePixelFormatARB, (HDC hdc, const int *piAttribIList, const FLOAT *pfAttribFList, UINT nMaxFormats, int *piFormats, UINT *nNumFormats));
GL_FUNC_DEFINE(BOOL, wglSwapIntervalEXT, (int interval));
GL_FUNC_DEFINE(const char*, wglGetExtensionsStringEXT, (void));

#if (defined(DEBUG) && DEBUG) || (defined(INTERNAL) && INTERNAL)
    static const int _GL_FUNC_COUNT = __COUNTER__ - _GL_FUNC_START - 1;
#endif

#define WGL_CONTEXT_MAJOR_VERSION_ARB 0x2091
#define WGL_CONTEXT_MINOR_VERSION_ARB 0x2092
#define WGL_CONTEXT_LAYER_PLANE_ARB 0x2093
#define WGL_CONTEXT_FLAGS_ARB 0x2094
#define WGL_CONTEXT_PROFILE_MASK_ARB 0x9126

#define WGL_CONTEXT_DEBUG_BIT_ARB 0x0001
#define WGL_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB 0x0002

#define WGL_CONTEXT_CORE_PROFILE_BIT_ARB 0x00000001
#define WGL_CONTEXT_COMPATIBILITY_PROFILE_BIT_ARB 0x00000002

#define WGL_DRAW_TO_WINDOW_ARB 0x2001
#define WGL_ACCELERATION_ARB 0x2003
#define WGL_SUPPORT_OPENGL_ARB 0x2010
#define WGL_DOUBLE_BUFFER_ARB 0x2011
#define WGL_PIXEL_TYPE_ARB 0x2013

#define WGL_TYPE_RGBA_ARB 0x202B
#define WGL_FULL_ACCELERATION_ARB 0x2027

#define WGL_FRAMEBUFFER_SRGB_CAPABLE_ARB 0x20A9

#define WGL_RED_BITS_ARB 0x2015
#define WGL_GREEN_BITS_ARB 0x2017
#define WGL_BLUE_BITS_ARB 0x2019
#define WGL_ALPHA_BITS_ARB 0x201B
#define WGL_DEPTH_BITS_ARB 0x2022
#define WGL_STENCIL_BITS_ARB 0x2023

#define WGL_SAMPLE_BUFFERS_ARB 0x2041
#define WGL_SAMPLES_ARB 0x2042

struct OpenglRenderer {
    HGLRC openGLRC;
};

static inline
void set_pixel_format(HDC const hdc, int32 multisampling = 0) NO_EXCEPT
{
    // The pixel format of a window can only be set once
    // The window already has one if the OpenGL context is created again (e.g. runtime switch of the gpu api)
    if (GetPixelFormat(hdc)) {
        return;
    }

    int32 suggested_pixel_format_idx = 0;
    uint32 extended_pick = 0;

    if (wglChoosePixelFormatARB) {
        const int32 attr_list[] = {
            WGL_DRAW_TO_WINDOW_ARB, GL_TRUE,
            WGL_ACCELERATION_ARB, WGL_FULL_ACCELERATION_ARB,
            WGL_SUPPORT_OPENGL_ARB, GL_TRUE,
            WGL_DOUBLE_BUFFER_ARB, GL_TRUE,
            WGL_PIXEL_TYPE_ARB, WGL_TYPE_RGBA_ARB,
            WGL_FRAMEBUFFER_SRGB_CAPABLE_ARB, GL_TRUE,
            // The window framebuffer is used directly as render target if there is no post effect
            WGL_DEPTH_BITS_ARB, 24,
            WGL_STENCIL_BITS_ARB, 8,
            multisampling > 0 ? WGL_SAMPLE_BUFFERS_ARB : 0, (int32) (multisampling > 0),
            WGL_SAMPLES_ARB, multisampling, // MSAA
            0, // This signals the end of the attr_list
        };

        const BOOL chosen = wglChoosePixelFormatARB(
            hdc, attr_list, 0, 1, &suggested_pixel_format_idx, &extended_pick
        );

        if (!chosen || !extended_pick) {
            uint32 error = (uint32) GetLastError();
            LOG_1(
                "[WARNING] wglChoosePixelFormatARB failed (error %d), using ChoosePixelFormat",
                error
            );
        }
    }

    if(!extended_pick) {
        PIXELFORMATDESCRIPTOR desired_pixel_format = {};
        desired_pixel_format.nSize = sizeof(desired_pixel_format);
        desired_pixel_format.nVersion = 1;
        desired_pixel_format.dwFlags = PFD_SUPPORT_OPENGL | PFD_DRAW_TO_WINDOW | PFD_DOUBLEBUFFER;
        desired_pixel_format.iPixelType = PFD_TYPE_RGBA;
        desired_pixel_format.cColorBits = 32;
        desired_pixel_format.cAlphaBits = 8;
        desired_pixel_format.cDepthBits = 24;
        desired_pixel_format.iLayerType = PFD_MAIN_PLANE;

        suggested_pixel_format_idx = ChoosePixelFormat(hdc, &desired_pixel_format);

        if (!suggested_pixel_format_idx) {
            uint32 error = (uint32) GetLastError();
            LOG_1(
                "[ERROR] ChoosePixelFormat failed (error %d)",
                error
            );

            return;
        }
    }

    PIXELFORMATDESCRIPTOR suggested_pixel_format;
    if (!DescribePixelFormat(
            hdc, suggested_pixel_format_idx,
            sizeof(suggested_pixel_format), &suggested_pixel_format
        )
    ) {
        uint32 error = (uint32) GetLastError();
        LOG_1(
            "[ERROR] DescribePixelFormat failed for format %d (error %d)",
            suggested_pixel_format_idx,
            error
        );

        return;
    }

    if (!SetPixelFormat(hdc, suggested_pixel_format_idx, &suggested_pixel_format)) {
        uint32 error = (uint32) GetLastError();
        LOG_1(
            "[ERROR] SetPixelFormat failed for format %d (error %d)",
            suggested_pixel_format_idx,
            error
        );
    }
}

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
void opengl_init_wgl() NO_EXCEPT
{
    wglChoosePixelFormatARB = (type_wglChoosePixelFormatARB *) wglGetProcAddress("wglChoosePixelFormatARB");
    wglCreateContextAttribsARB = (type_wglCreateContextAttribsARB *) wglGetProcAddress("wglCreateContextAttribsARB");
    wglSwapIntervalEXT = (type_wglSwapIntervalEXT *) wglGetProcAddress("wglSwapIntervalEXT");
    wglGetExtensionsStringEXT = (type_wglGetExtensionsStringEXT *) wglGetProcAddress("wglGetExtensionsStringEXT");
}

bool gl_extensions_load() NO_EXCEPT
{
    WNDCLASSW wc = {
        0, DefWindowProcW, 0, 0, GetModuleHandle(0),
        NULL, NULL, NULL, NULL, L"WGLLoader"
    };

    // The class is unregistered at the end, but a runtime switch of the gpu api loads the opengl library again
    // (e.g. after an early return) -> an existing class is fine
    if (!RegisterClassW(&wc) && GetLastError() != ERROR_CLASS_ALREADY_EXISTS) {
        uint32 error = (uint32) GetLastError();
        LOG_1(
            "[ERROR] Failed to register the WGL loader class (error %d)",
            error
        );

        return false;
    }

    HWND const window = CreateWindowExW(
        0, wc.lpszClassName, L"ExtensionLoader", 0,
        CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT, CW_USEDEFAULT,
        0, 0, wc.hInstance, 0
    );

    if (!window) {
        uint32 error = (uint32) GetLastError();
        LOG_1(
            "[ERROR] Failed to create the WGL loader window (error %d)",
            error
        );

        return false;
    }

    HDC const hdc = GetDC(window);
    if (!hdc) {
        uint32 error = (uint32) GetLastError();
        LOG_1(
            "[ERROR] Failed to get the WGL loader DC (error %d)",
            error
        );

        DestroyWindow(window);

        return false;
    }

    set_pixel_format(hdc); // legacy path only, that's fine for a throwaway dummy context

    HGLRC const openGLRC = wglCreateContext(hdc);
    if (!openGLRC) {
        uint32 error = (uint32) GetLastError();
        LOG_1(
            "[ERROR] wglCreateContext failed for the WGL loader (error %d)",
            error
        );

        ReleaseDC(window, hdc);
        DestroyWindow(window);

        return false;
    }

    if (!wglMakeCurrent(hdc, openGLRC)) {
        uint32 error = (uint32) GetLastError();
        LOG_1(
            "[ERROR] wglMakeCurrent failed for the WGL loader (error %d)",
            error
        );

        wglDeleteContext(openGLRC);
        ReleaseDC(window, hdc);
        DestroyWindow(window);

        return false;
    }

    // Fetch WGL/GL function pointers HERE, while this context is current.
    opengl_init_wgl();

    if (!wglCreateContextAttribsARB) {
        LOG_1("[WARNING] wglCreateContextAttribsARB is not available");
    }

    if (!wglChoosePixelFormatARB) {
        LOG_1("[WARNING] wglChoosePixelFormatARB is not available");
    }

    bool ok = false;
    if (wglGetExtensionsStringEXT) {
        const char* const extension = wglGetExtensionsStringEXT();
        if (extension) {
            const char* pos = extension;

            while (*pos) {
                while (*pos == ' ' || *pos == '\t' || *pos == '\r' || *pos == '\n') {
                    ++pos;
                }

                const char* end = pos;
                while (*end && !(*end == ' ' || *end == '\t' || *end == '\r' || *end == '\n')) {
                    ++end;
                }

                pos = end;
            }

            ok = true;
        } else {
            LOG_1("[WARNING] wglGetExtensionsStringEXT returned NULL");
        }
    } else {
        LOG_1("[WARNING] WGL_EXT_extensions_string is not available");
    }

    wglMakeCurrent(NULL, NULL);
    wglDeleteContext(openGLRC);
    ReleaseDC(window, hdc);
    DestroyWindow(window);
    UnregisterClassW(wc.lpszClassName, wc.hInstance);

    return ok;
}

const int _win32_opengl_attribs[] = {
    WGL_CONTEXT_MAJOR_VERSION_ARB, 4,
    WGL_CONTEXT_MINOR_VERSION_ARB, 6,
    WGL_CONTEXT_FLAGS_ARB, WGL_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB,
    WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
    0,
};

static inline
void opengl_init_gl() NO_EXCEPT
{
    glGetStringi = (type_glGetStringi *) wglGetProcAddress("glGetStringi");
    glProgramUniform1i = (type_glProgramUniform1i *) wglGetProcAddress("glProgramUniform1i");
    glProgramUniform1iv = (type_glProgramUniform1iv *) wglGetProcAddress("glProgramUniform1iv");
    glProgramUniform1ui = (type_glProgramUniform1ui *) wglGetProcAddress("glProgramUniform1ui");
    glProgramUniform1f = (type_glProgramUniform1f *) wglGetProcAddress("glProgramUniform1f");
    glProgramUniform2fv = (type_glProgramUniform2fv *) wglGetProcAddress("glProgramUniform2fv");
    glProgramUniform3fv = (type_glProgramUniform3fv *) wglGetProcAddress("glProgramUniform3fv");
    glProgramUniform4fv = (type_glProgramUniform4fv *) wglGetProcAddress("glProgramUniform4fv");
    glProgramUniformMatrix2fv = (type_glProgramUniformMatrix2fv *) wglGetProcAddress("glProgramUniformMatrix2fv");
    glProgramUniformMatrix3fv = (type_glProgramUniformMatrix3fv *) wglGetProcAddress("glProgramUniformMatrix3fv");
    glProgramUniformMatrix4fv = (type_glProgramUniformMatrix4fv *) wglGetProcAddress("glProgramUniformMatrix4fv");
    glTexImage2DMultisample = (type_glTexImage2DMultisample *) wglGetProcAddress("glTexImage2DMultisample");
    glCreateTextures = (type_glCreateTextures *) wglGetProcAddress("glCreateTextures");
    glTextureStorage2D = (type_glTextureStorage2D *) wglGetProcAddress("glTextureStorage2D");
    glTextureSubImage2D = (type_glTextureSubImage2D *) wglGetProcAddress("glTextureSubImage2D");
    glTextureStorage3D = (type_glTextureStorage3D *) wglGetProcAddress("glTextureStorage3D");
    glTextureSubImage3D = (type_glTextureSubImage3D *) wglGetProcAddress("glTextureSubImage3D");
    glBindImageTexture = (type_glBindImageTexture *) wglGetProcAddress("glBindImageTexture");
    glDispatchCompute = (type_glDispatchCompute *) wglGetProcAddress("glDispatchCompute");
    glMemoryBarrier = (type_glMemoryBarrier *) wglGetProcAddress("glMemoryBarrier");
    glTextureView = (type_glTextureView *) wglGetProcAddress("glTextureView");
    glFenceSync = (type_glFenceSync *) wglGetProcAddress("glFenceSync");
    glClientWaitSync = (type_glClientWaitSync *) wglGetProcAddress("glClientWaitSync");
    glDeleteSync = (type_glDeleteSync *) wglGetProcAddress("glDeleteSync");
    glCreateQueries = (type_glCreateQueries *) wglGetProcAddress("glCreateQueries");
    glDeleteQueries = (type_glDeleteQueries *) wglGetProcAddress("glDeleteQueries");
    glQueryCounter = (type_glQueryCounter *) wglGetProcAddress("glQueryCounter");
    glGetQueryObjectiv = (type_glGetQueryObjectiv *) wglGetProcAddress("glGetQueryObjectiv");
    glGetQueryObjectui64v = (type_glGetQueryObjectui64v *) wglGetProcAddress("glGetQueryObjectui64v");
    glCreateFramebuffers = (type_glCreateFramebuffers *) wglGetProcAddress("glCreateFramebuffers");
    glCreateRenderbuffers = (type_glCreateRenderbuffers *) wglGetProcAddress("glCreateRenderbuffers");
    glBindTextureUnit = (type_glBindTextureUnit *) wglGetProcAddress("glBindTextureUnit");
    glBindFramebuffer = (type_glBindFramebuffer *) wglGetProcAddress("glBindFramebuffer");
    glGenFramebuffers = (type_glGenFramebuffers *) wglGetProcAddress("glGenFramebuffers");
    glFramebufferTexture = (type_glFramebufferTexture *) wglGetProcAddress("glFramebufferTexture");
    glNamedFramebufferTexture = (type_glNamedFramebufferTexture *) wglGetProcAddress("glNamedFramebufferTexture");
    glNamedFramebufferDrawBuffer = (type_glNamedFramebufferDrawBuffer *) wglGetProcAddress("glNamedFramebufferDrawBuffer");
    glClearNamedFramebufferfv = (type_glClearNamedFramebufferfv *) wglGetProcAddress("glClearNamedFramebufferfv");
    glFramebufferTexture2D = (type_glFramebufferTexture2D *) wglGetProcAddress("glFramebufferTexture2D");
    glCheckFramebufferStatus = (type_glCheckFramebufferStatus *) wglGetProcAddress("glCheckFramebufferStatus");
    glCheckNamedFramebufferStatus = (type_glCheckNamedFramebufferStatus *) wglGetProcAddress("glCheckNamedFramebufferStatus");
    glBlitFramebuffer = (type_glBlitFramebuffer *) wglGetProcAddress("glBlitFramebuffer");
    glBlitNamedFramebuffer = (type_glBlitNamedFramebuffer *) wglGetProcAddress("glBlitNamedFramebuffer");
    glAttachShader = (type_glAttachShader *) wglGetProcAddress("glAttachShader");
    glCompileShader = (type_glCompileShader *) wglGetProcAddress("glCompileShader");
    glCreateProgram = (type_glCreateProgram *) wglGetProcAddress("glCreateProgram");
    glCreateShader = (type_glCreateShader *) wglGetProcAddress("glCreateShader");
    glLinkProgram = (type_glLinkProgram *) wglGetProcAddress("glLinkProgram");
    glShaderSource = (type_glShaderSource *) wglGetProcAddress("glShaderSource");
    glUseProgram = (type_glUseProgram *) wglGetProcAddress("glUseProgram");
    glGetProgramInfoLog = (type_glGetProgramInfoLog *) wglGetProcAddress("glGetProgramInfoLog");
    glGetShaderInfoLog = (type_glGetShaderInfoLog *) wglGetProcAddress("glGetShaderInfoLog");
    glValidateProgram = (type_glValidateProgram *) wglGetProcAddress("glValidateProgram");
    glGetProgramiv = (type_glGetProgramiv *) wglGetProcAddress("glGetProgramiv");
    glGetUniformLocation = (type_glGetUniformLocation *) wglGetProcAddress("glGetUniformLocation");
    glUniform4fv = (type_glUniform4fv *) wglGetProcAddress("glUniform4fv");
    glUniform4i = (type_glUniform4i *) wglGetProcAddress("glUniform4i");
    glUniform4ui = (type_glUniform4ui *) wglGetProcAddress("glUniform4ui");
    glUniform1i = (type_glUniform1i *) wglGetProcAddress("glUniform1i");
    glUniform1ui = (type_glUniform1ui *) wglGetProcAddress("glUniform1ui");
    glUniform1iv = (type_glUniform1iv *) wglGetProcAddress("glUniform1iv");
    glUniform1f = (type_glUniform1f *) wglGetProcAddress("glUniform1f");
    glUniform1fv = (type_glUniform1fv *) wglGetProcAddress("glUniform1fv");
    glUniform2fv = (type_glUniform2fv *) wglGetProcAddress("glUniform2fv");
    glUniform3fv = (type_glUniform3fv *) wglGetProcAddress("glUniform3fv");
    glUniform3iv = (type_glUniform3iv *) wglGetProcAddress("glUniform3iv");
    glUniform3i = (type_glUniform3i *) wglGetProcAddress("glUniform3i");
    glUniform3f = (type_glUniform3f *) wglGetProcAddress("glUniform3f");
    glEnableVertexAttribArray = (type_glEnableVertexAttribArray *) wglGetProcAddress("glEnableVertexAttribArray");
    glEnableVertexArrayAttrib = (type_glEnableVertexArrayAttrib *) wglGetProcAddress("glEnableVertexArrayAttrib");
    glVertexAttribBinding = (type_glVertexAttribBinding *) wglGetProcAddress("glVertexAttribBinding");
    glVertexArrayAttribBinding = (type_glVertexArrayAttribBinding *) wglGetProcAddress("glVertexArrayAttribBinding");
    glVertexArrayBindingDivisor = (type_glVertexArrayBindingDivisor *) wglGetProcAddress("glVertexArrayBindingDivisor");
    glVertexArrayAttribIFormat = (type_glVertexArrayAttribIFormat *) wglGetProcAddress("glVertexArrayAttribIFormat");
    glDisableVertexAttribArray = (type_glDisableVertexAttribArray *) wglGetProcAddress("glDisableVertexAttribArray");
    glGetAttribLocation = (type_glGetAttribLocation *) wglGetProcAddress("glGetAttribLocation");
    glVertexAttribPointer = (type_glVertexAttribPointer *) wglGetProcAddress("glVertexAttribPointer");
    glVertexAttribIPointer = (type_glVertexAttribIPointer *) wglGetProcAddress("glVertexAttribIPointer");
    glBindVertexArray = (type_glBindVertexArray *) wglGetProcAddress("glBindVertexArray");
    glGenVertexArrays = (type_glGenVertexArrays *) wglGetProcAddress("glGenVertexArrays");
    glCreateVertexArrays = (type_glCreateVertexArrays *) wglGetProcAddress("glCreateVertexArrays");
    glVertexArrayVertexBuffer = (type_glVertexArrayVertexBuffer *) wglGetProcAddress("glVertexArrayVertexBuffer");
    glVertexArrayElementBuffer = (type_glVertexArrayElementBuffer *) wglGetProcAddress("glVertexArrayElementBuffer");
    glCreateBuffers = (type_glCreateBuffers *) wglGetProcAddress("glCreateBuffers");
    glBindBuffer = (type_glBindBuffer *) wglGetProcAddress("glBindBuffer");
    glBindVertexBuffer = (type_glBindVertexBuffer *) wglGetProcAddress("glBindVertexBuffer");
    glBindBufferBase = (type_glBindBufferBase *) wglGetProcAddress("glBindBufferBase");
    glBufferSubData = (type_glBufferSubData *) wglGetProcAddress("glBufferSubData");
    glNamedBufferSubData = (type_glNamedBufferSubData *) wglGetProcAddress("glNamedBufferSubData");
    glGenBuffers = (type_glGenBuffers *) wglGetProcAddress("glGenBuffers");
    glGenRenderbuffers = (type_glGenRenderbuffers *) wglGetProcAddress("glGenRenderbuffers");
    glBindRenderbuffer = (type_glBindRenderbuffer *) wglGetProcAddress("glBindRenderbuffer");
    glRenderbufferStorage = (type_glRenderbufferStorage *) wglGetProcAddress("glRenderbufferStorage");
    glNamedRenderbufferStorage = (type_glNamedRenderbufferStorage *) wglGetProcAddress("glNamedRenderbufferStorage");
    glRenderbufferStorageMultisample = (type_glRenderbufferStorageMultisample *) wglGetProcAddress("glRenderbufferStorageMultisample");
    glNamedRenderbufferStorageMultisample = (type_glNamedRenderbufferStorageMultisample *) wglGetProcAddress("glNamedRenderbufferStorageMultisample");
    glFramebufferRenderbuffer = (type_glFramebufferRenderbuffer *) wglGetProcAddress("glFramebufferRenderbuffer");
    glNamedFramebufferRenderbuffer = (type_glNamedFramebufferRenderbuffer *) wglGetProcAddress("glNamedFramebufferRenderbuffer");
    glBufferData = (type_glBufferData *) wglGetProcAddress("glBufferData");
    glNamedBufferData = (type_glNamedBufferData *) wglGetProcAddress("glNamedBufferData");
    glBufferStorage = (type_glBufferStorage *) wglGetProcAddress("glBufferStorage");
    glNamedBufferStorage = (type_glNamedBufferStorage *) wglGetProcAddress("glNamedBufferStorage");
    glMapBufferRange = (type_glMapBufferRange *) wglGetProcAddress("glMapBufferRange");
    glMapNamedBufferRange = (type_glMapNamedBufferRange *) wglGetProcAddress("glMapNamedBufferRange");
    glBindBufferRange = (type_glBindBufferRange *) wglGetProcAddress("glBindBufferRange");
    glCopyBufferSubData = (type_glCopyBufferSubData *) wglGetProcAddress("glCopyBufferSubData");
    glCopyNamedBufferSubData = (type_glCopyNamedBufferSubData *) wglGetProcAddress("glCopyNamedBufferSubData");
    glUnmapBuffer = (type_glUnmapBuffer *) wglGetProcAddress("glUnmapBuffer");
    glUnmapNamedBuffer = (type_glUnmapNamedBuffer *) wglGetProcAddress("glUnmapNamedBuffer");
    glFlushMappedBufferRange = (type_glFlushMappedBufferRange *) wglGetProcAddress("glFlushMappedBufferRange");
    glFlushMappedNamedBufferRange = (type_glFlushMappedNamedBufferRange *) wglGetProcAddress("glFlushMappedNamedBufferRange");
    glActiveTexture = (type_glActiveTexture *) wglGetProcAddress("glActiveTexture");
    glDeleteProgram = (type_glDeleteProgram *) wglGetProcAddress("glDeleteProgram");
    glDeleteVertexArrays = (type_glDeleteVertexArrays *) wglGetProcAddress("glDeleteVertexArrays");
    glDeleteShader = (type_glDeleteShader *) wglGetProcAddress("glDeleteShader");
    glDeleteFramebuffers = (type_glDeleteFramebuffers *) wglGetProcAddress("glDeleteFramebuffers");
    glDeleteRenderbuffers = (type_glDeleteRenderbuffers *) wglGetProcAddress("glDeleteRenderbuffers");
    glDrawBuffers = (type_glDrawBuffers *) wglGetProcAddress("glDrawBuffers");
    glTexImage3D = (type_glTexImage3D *) wglGetProcAddress("glTexImage3D");
    glTexSubImage3D = (type_glTexSubImage3D *) wglGetProcAddress("glTexSubImage3D");
    glDrawElementsBaseVertex = (type_glDrawElementsBaseVertex *) wglGetProcAddress("glDrawElementsBaseVertex");
    glGenerateMipmap = (type_glGenerateMipmap *) wglGetProcAddress("glGenerateMipmap");
    glGenerateTextureMipmap = (type_glGenerateTextureMipmap *) wglGetProcAddress("glGenerateTextureMipmap");
    glDetachShader = (type_glDetachShader *) wglGetProcAddress("glDetachShader");
    glDeleteBuffers = (type_glDeleteBuffers *) wglGetProcAddress("glDeleteBuffers");
    glUniformMatrix2fv = (type_glUniformMatrix2fv *) wglGetProcAddress("glUniformMatrix2fv");
    glUniformMatrix3fv = (type_glUniformMatrix3fv *) wglGetProcAddress("glUniformMatrix3fv");
    glUniformMatrix4fv = (type_glUniformMatrix4fv *) wglGetProcAddress("glUniformMatrix4fv");
    glGetShaderiv = (type_glGetShaderiv *) wglGetProcAddress("glGetShaderiv");
    glDrawArraysInstanced = (type_glDrawArraysInstanced *) wglGetProcAddress("glDrawArraysInstanced");
    glMultiDrawArraysIndirect = (type_glMultiDrawArraysIndirect *) wglGetProcAddress("glMultiDrawArraysIndirect");
    glMultiDrawElementsIndirect = (type_glMultiDrawElementsIndirect *) wglGetProcAddress("glMultiDrawElementsIndirect");
    glDrawElementsInstancedBaseInstance = (type_glDrawElementsInstancedBaseInstance *) wglGetProcAddress("glDrawElementsInstancedBaseInstance");
    glDrawElementsInstanced = (type_glDrawElementsInstanced *) wglGetProcAddress("glDrawElementsInstanced");
    glProgramParameteri = (type_glProgramParameteri *) wglGetProcAddress("glProgramParameteri");
    glGetProgramBinary = (type_glGetProgramBinary *) wglGetProcAddress("glGetProgramBinary");
    glProgramBinary = (type_glProgramBinary *) wglGetProcAddress("glProgramBinary");
    glTextureParameteri = (type_glTextureParameteri *) wglGetProcAddress("glTextureParameteri");
    glDebugMessageCallback = (type_glDebugMessageCallback *) wglGetProcAddress("glDebugMessageCallback");
    glVertexAttribFormat = (type_glVertexAttribFormat *) wglGetProcAddress("glVertexAttribFormat");
    glVertexArrayAttribFormat = (type_glVertexArrayAttribFormat *) wglGetProcAddress("glVertexArrayAttribFormat");
    glVertexAttribIFormat = (type_glVertexAttribIFormat *) wglGetProcAddress("glVertexAttribIFormat");
    glObjectLabel = (type_glObjectLabel *) wglGetProcAddress("glObjectLabel");
    glObjectPtrLabel = (type_glObjectPtrLabel *) wglGetProcAddress("glObjectPtrLabel");
    glPushDebugGroup = (type_glPushDebugGroup *) wglGetProcAddress("glPushDebugGroup");
    glPopDebugGroup = (type_glPopDebugGroup *) wglGetProcAddress("glPopDebugGroup");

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
        glMakeBufferResidentNV = (type_glMakeBufferResidentNV *) wglGetProcAddress("glMakeBufferResidentNV");
        glMakeBufferNonResidentNV = (type_glMakeBufferNonResidentNV *) wglGetProcAddress("glMakeBufferNonResidentNV");
        glGetBufferParameterui64vNV = (type_glGetBufferParameterui64vNV *) wglGetProcAddress("glGetBufferParameterui64vNV");
        glVertexAttribFormatNV = (type_glVertexAttribFormatNV *) wglGetProcAddress("glVertexAttribFormatNV");
    }
}

inline
void opengl_destroy(Window* const window) NO_EXCEPT
{
    WindowPlatform* const platform_window = (WindowPlatform *) window->platform_window;
    OpenglRenderer* const context = (OpenglRenderer *) window->gpu_api_context;

    wglMakeCurrent(NULL, NULL);
    wglDeleteContext(context->openGLRC);
    ReleaseDC(platform_window->hwnd, platform_window->hdc);
}

void opengl_instance_create(Window* const __restrict window, int32 multisample = 0) NO_EXCEPT
{
    LOG_1("[INFO] Load opengl");
    // loading in thread
    // gl_extensions_load();

    WindowPlatform* const platform_window = (WindowPlatform *) window->platform_window;
    OpenglRenderer* const context = (OpenglRenderer *) window->gpu_api_context;

    platform_window->hdc = GetDC(platform_window->hwnd);
    if (!platform_window->hdc) {
        uint32 error = (uint32) GetLastError();
        LOG_1(
            "[ERROR] Failed to get the window DC (error %d)",
            error
        );

        return;
    }

    set_pixel_format(platform_window->hdc, multisample);

    context->openGLRC = 0;
    if (wglCreateContextAttribsARB) {
        context->openGLRC = wglCreateContextAttribsARB(platform_window->hdc, 0, _win32_opengl_attribs);

        if (!context->openGLRC) {
            uint32 error = (uint32) GetLastError();
            LOG_1(
                "[WARNING] 4.6 core context creation failed (error %d), using a legacy context",
                error
            );
        }
    } else {
        LOG_1("[WARNING] wglCreateContextAttribsARB unavailable, using a legacy context");
    }

    if (!context->openGLRC) {
        context->openGLRC = wglCreateContext(platform_window->hdc);

        if (!context->openGLRC) {
            uint32 error = (uint32) GetLastError();
            LOG_1(
                "[ERROR] wglCreateContext failed (error %d)",
                error
            );

            return;
        }
    }

    if(!wglMakeCurrent(platform_window->hdc, context->openGLRC)) {
        uint32 error = (uint32) GetLastError();
        LOG_1(
            "[ERROR] wglMakeCurrent failed (error %d)",
            error
        );

        wglDeleteContext(context->openGLRC);
        context->openGLRC = 0;

        return;
    }

    // Log the context we actually got. A 4.5 driver ends up here after the
    // 4.6 request above failed, which explains later shader compile failures.
    const char* const gl_version = (const char *) glGetString(GL_VERSION);
    const char* const gl_renderer = (const char *) glGetString(GL_RENDERER);

    if (gl_version && gl_renderer) {
        LOG_1(
            "[INFO] Opengl context: %s (%s)",
            gl_version,
            gl_renderer
        );
    } else if (gl_version) {
        LOG_1("[INFO] Opengl context: %s", gl_version);
    }

    opengl_init_gl();

    if (wglSwapIntervalEXT) {
        wglSwapIntervalEXT(0);
    }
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
    const WindowPlatform* const platform_window = (const WindowPlatform *) window->platform_window;
    const OpenglRenderer* const context = (const OpenglRenderer *) window->gpu_api_context;

    if (!wglCreateContextAttribsARB || !context->openGLRC) {
        return NULL;
    }

    return (void *) wglCreateContextAttribsARB(platform_window->hdc, context->openGLRC, _win32_opengl_attribs);
}

// Makes a shared context active on the calling thread, it must not render into the window
inline
bool opengl_shared_context_bind(const Window* const window, void* const shared_context) NO_EXCEPT
{
    const WindowPlatform* const platform_window = (const WindowPlatform *) window->platform_window;

    return wglMakeCurrent(platform_window->hdc, (HGLRC) shared_context) != 0;
}

inline
void opengl_shared_context_unbind(const Window* const) NO_EXCEPT
{
    wglMakeCurrent(NULL, NULL);
}

// The context must not be active on any thread
inline
void opengl_shared_context_delete(const Window* const, void* const shared_context) NO_EXCEPT
{
    wglDeleteContext((HGLRC) shared_context);
}

inline
void gpuapi_swap_buffers(const Window* const window) NO_EXCEPT
{
    WindowPlatform* const platform_window = (WindowPlatform *) window->platform_window;
    SwapBuffers(platform_window->hdc);
}

#endif