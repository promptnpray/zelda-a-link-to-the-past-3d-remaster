// OpenGL in a browser (WebGL 2). Included in place of gl_core: it has everything the program uses, and stands in
// for the few calls of the desktop that a browser does not know.
#ifndef HD2D_WEB_GL_H_
#define HD2D_WEB_GL_H_
#include <GLES3/gl3.h>
#include <GLES2/gl2ext.h>
#include <stdbool.h>
#include <emscripten.h>

#ifdef __cplusplus
extern "C" {
#endif
extern int g_hd2d_slim;
#ifdef __cplusplus
}
#endif
#ifndef GL_BGRA
#define GL_BGRA GL_RGBA  // main.c already turns the colours round, see OpenGLRenderer_EndDraw
#endif
#define GL_UNSIGNED_INT_8_8_8_8_REV GL_UNSIGNED_BYTE
#ifndef GL_RED
#define GL_RED 0x1903
#endif

static inline int ogl_LoadFunctions(void) { return 1; }
static inline int ogl_IsVersionGEQ(int major, int minor) { (void)major, (void)minor; return 1; }

static inline void WebGl_MultiDrawArrays(GLenum mode, const GLint *first, const GLsizei *count, GLsizei n) {
  for (GLsizei i = 0; i < n; i++) if (count[i] > 0) glDrawArrays(mode, first[i], count[i]);
}
#define glMultiDrawArrays WebGl_MultiDrawArrays

// Only ever used to keep a picture out of the second target, the depths. Leaving that target out does the same.
// g_hd2d_slim: the scene has no second target at all, see Renderer::Draw
static inline void WebGl_ColorMaski(GLuint which, GLboolean r, GLboolean g, GLboolean b, GLboolean a) {
  if (g_hd2d_slim) return;
  (void)which, (void)g, (void)b, (void)a;
  const GLenum bufs[2] = { GL_COLOR_ATTACHMENT0, (GLenum)(r ? GL_COLOR_ATTACHMENT1 : GL_NONE) };
  glDrawBuffers(2, bufs);
}
#define glColorMaski WebGl_ColorMaski

// Blending in the first target only. The second one is always written with an alpha of 1, so blending replaces it.
static inline void WebGl_Enablei(GLenum what, GLuint which) { (void)which; glEnable(what); }
#define glEnablei WebGl_Enablei

static inline void WebGl_DrawBuffer(GLenum buf) { glDrawBuffers(1, &buf); }
#define glDrawBuffer WebGl_DrawBuffer
#endif
