#pragma once
// Windows OpenGL 4.1 Core loader and header hygiene for GRIDLOCK '02

#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef _USE_MATH_DEFINES
#define _USE_MATH_DEFINES
#endif
#ifndef WINVER
#define WINVER 0x0A00
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

#include <windows.h>
#include <mmsystem.h>
#include <shlobj.h>
#include <dwmapi.h>
#include <GL/gl.h>
#include <GL/glext.h>
#include <GL/wglext.h>

#include <cstdio>
#include <cstdint>

// Undefine Windows macros that collide with identifiers in gridlock.cpp
#undef near
#undef far
#undef NEAR
#undef FAR
#undef min
#undef max
#undef ERROR
#undef DELETE
#undef TRANSPARENT
#undef IN
#undef OUT
#undef small
#undef RGB
#undef Yield
#undef CreateWindow
#undef PlaySound
#undef DrawText
#undef LoadImage
#undef GetObject
#undef Polygon
#undef Rectangle
#undef Ellipse

#ifndef GL_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_TEXTURE_MAX_ANISOTROPY_EXT 0x84FE
#endif
#ifndef GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT
#define GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT 0x84FF
#endif

// Prefer discrete GPU on dual-GPU laptops (NVIDIA Optimus / AMD PowerXpress)
extern "C" {
__declspec(dllexport) unsigned long NvOptimusEnablement = 1;
__declspec(dllexport) int AmdPowerXpressRequestHighPerformance = 1;
}

// WGL extension function pointers
static PFNWGLCHOOSEPIXELFORMATARBPROC p_wglChoosePixelFormatARB = nullptr;
static PFNWGLCREATECONTEXTATTRIBSARBPROC p_wglCreateContextAttribsARB = nullptr;
static PFNWGLSWAPINTERVALEXTPROC p_wglSwapIntervalEXT = nullptr;

// OpenGL 1.2 - 4.1 Core function list
#define WIN_GL_LIST(X) \
  X(PFNGLACTIVETEXTUREPROC, glActiveTexture) \
  X(PFNGLATTACHSHADERPROC, glAttachShader) \
  X(PFNGLBEGINQUERYPROC, glBeginQuery) \
  X(PFNGLBINDBUFFERPROC, glBindBuffer) \
  X(PFNGLBINDBUFFERBASEPROC, glBindBufferBase) \
  X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) \
  X(PFNGLBINDRENDERBUFFERPROC, glBindRenderbuffer) \
  X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray) \
  X(PFNGLBLENDFUNCSEPARATEPROC, glBlendFuncSeparate) \
  X(PFNGLBLITFRAMEBUFFERPROC, glBlitFramebuffer) \
  X(PFNGLBUFFERDATAPROC, glBufferData) \
  X(PFNGLCOMPILESHADERPROC, glCompileShader) \
  X(PFNGLCREATEPROGRAMPROC, glCreateProgram) \
  X(PFNGLCREATESHADERPROC, glCreateShader) \
  X(PFNGLDELETEBUFFERSPROC, glDeleteBuffers) \
  X(PFNGLDELETEFRAMEBUFFERSPROC, glDeleteFramebuffers) \
  X(PFNGLDELETERENDERBUFFERSPROC, glDeleteRenderbuffers) \
  X(PFNGLDELETESHADERPROC, glDeleteShader) \
  X(PFNGLDELETEVERTEXARRAYSPROC, glDeleteVertexArrays) \
  X(PFNGLDRAWELEMENTSINSTANCEDPROC, glDrawElementsInstanced) \
  X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) \
  X(PFNGLENDQUERYPROC, glEndQuery) \
  X(PFNGLFRAMEBUFFERRENDERBUFFERPROC, glFramebufferRenderbuffer) \
  X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D) \
  X(PFNGLFRAMEBUFFERTEXTURELAYERPROC, glFramebufferTextureLayer) \
  X(PFNGLGENBUFFERSPROC, glGenBuffers) \
  X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers) \
  X(PFNGLGENQUERIESPROC, glGenQueries) \
  X(PFNGLGENRENDERBUFFERSPROC, glGenRenderbuffers) \
  X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays) \
  X(PFNGLGENERATEMIPMAPPROC, glGenerateMipmap) \
  X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog) \
  X(PFNGLGETPROGRAMIVPROC, glGetProgramiv) \
  X(PFNGLGETQUERYOBJECTIVPROC, glGetQueryObjectiv) \
  X(PFNGLGETQUERYOBJECTUI64VPROC, glGetQueryObjectui64v) \
  X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog) \
  X(PFNGLGETSHADERIVPROC, glGetShaderiv) \
  X(PFNGLGETUNIFORMBLOCKINDEXPROC, glGetUniformBlockIndex) \
  X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) \
  X(PFNGLLINKPROGRAMPROC, glLinkProgram) \
  X(PFNGLMULTIDRAWARRAYSPROC, glMultiDrawArrays) \
  X(PFNGLRENDERBUFFERSTORAGEMULTISAMPLEPROC, glRenderbufferStorageMultisample) \
  X(PFNGLSAMPLEMASKIPROC, glSampleMaski) \
  X(PFNGLSHADERSOURCEPROC, glShaderSource) \
  X(PFNGLTEXIMAGE2DMULTISAMPLEPROC, glTexImage2DMultisample) \
  X(PFNGLTEXIMAGE3DPROC, glTexImage3D) \
  X(PFNGLTEXSUBIMAGE3DPROC, glTexSubImage3D) \
  X(PFNGLUNIFORM1FPROC, glUniform1f) \
  X(PFNGLUNIFORM1IPROC, glUniform1i) \
  X(PFNGLUNIFORM2FPROC, glUniform2f) \
  X(PFNGLUNIFORM3FPROC, glUniform3f) \
  X(PFNGLUNIFORM4FVPROC, glUniform4fv) \
  X(PFNGLUNIFORMBLOCKBINDINGPROC, glUniformBlockBinding) \
  X(PFNGLUNIFORMMATRIX4FVPROC, glUniformMatrix4fv) \
  X(PFNGLUSEPROGRAMPROC, glUseProgram) \
  X(PFNGLVERTEXATTRIB1FPROC, glVertexAttrib1f) \
  X(PFNGLVERTEXATTRIB4FPROC, glVertexAttrib4f) \
  X(PFNGLVERTEXATTRIBDIVISORPROC, glVertexAttribDivisor) \
  X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer)

#define WIN_GL_DECL(T, name) static T p_##name = nullptr;
WIN_GL_LIST(WIN_GL_DECL)
#undef WIN_GL_DECL

#define glActiveTexture p_glActiveTexture
#define glAttachShader p_glAttachShader
#define glBeginQuery p_glBeginQuery
#define glBindBuffer p_glBindBuffer
#define glBindBufferBase p_glBindBufferBase
#define glBindFramebuffer p_glBindFramebuffer
#define glBindRenderbuffer p_glBindRenderbuffer
#define glBindVertexArray p_glBindVertexArray
#define glBlendFuncSeparate p_glBlendFuncSeparate
#define glBlitFramebuffer p_glBlitFramebuffer
#define glBufferData p_glBufferData
#define glCompileShader p_glCompileShader
#define glCreateProgram p_glCreateProgram
#define glCreateShader p_glCreateShader
#define glDeleteBuffers p_glDeleteBuffers
#define glDeleteFramebuffers p_glDeleteFramebuffers
#define glDeleteRenderbuffers p_glDeleteRenderbuffers
#define glDeleteShader p_glDeleteShader
#define glDeleteVertexArrays p_glDeleteVertexArrays
#define glDrawElementsInstanced p_glDrawElementsInstanced
#define glEnableVertexAttribArray p_glEnableVertexAttribArray
#define glEndQuery p_glEndQuery
#define glFramebufferRenderbuffer p_glFramebufferRenderbuffer
#define glFramebufferTexture2D p_glFramebufferTexture2D
#define glFramebufferTextureLayer p_glFramebufferTextureLayer
#define glGenBuffers p_glGenBuffers
#define glGenFramebuffers p_glGenFramebuffers
#define glGenQueries p_glGenQueries
#define glGenRenderbuffers p_glGenRenderbuffers
#define glGenVertexArrays p_glGenVertexArrays
#define glGenerateMipmap p_glGenerateMipmap
#define glGetProgramInfoLog p_glGetProgramInfoLog
#define glGetProgramiv p_glGetProgramiv
#define glGetQueryObjectiv p_glGetQueryObjectiv
#define glGetQueryObjectui64v p_glGetQueryObjectui64v
#define glGetShaderInfoLog p_glGetShaderInfoLog
#define glGetShaderiv p_glGetShaderiv
#define glGetUniformBlockIndex p_glGetUniformBlockIndex
#define glGetUniformLocation p_glGetUniformLocation
#define glLinkProgram p_glLinkProgram
#define glMultiDrawArrays p_glMultiDrawArrays
#define glRenderbufferStorageMultisample p_glRenderbufferStorageMultisample
#define glSampleMaski p_glSampleMaski
#define glShaderSource p_glShaderSource
#define glTexImage2DMultisample p_glTexImage2DMultisample
#define glTexImage3D p_glTexImage3D
#define glTexSubImage3D p_glTexSubImage3D
#define glUniform1f p_glUniform1f
#define glUniform1i p_glUniform1i
#define glUniform2f p_glUniform2f
#define glUniform3f p_glUniform3f
#define glUniform4fv p_glUniform4fv
#define glUniformBlockBinding p_glUniformBlockBinding
#define glUniformMatrix4fv p_glUniformMatrix4fv
#define glUseProgram p_glUseProgram
#define glVertexAttrib1f p_glVertexAttrib1f
#define glVertexAttrib4f p_glVertexAttrib4f
#define glVertexAttribDivisor p_glVertexAttribDivisor
#define glVertexAttribPointer p_glVertexAttribPointer

static inline void *win_gl_proc(const char *name) {
  void *p = (void *)wglGetProcAddress(name);
  if (!p || p == (void *)0x1 || p == (void *)0x2 || p == (void *)0x3 || p == (void *)-1) {
    static HMODULE glMod = GetModuleHandleA("opengl32.dll");
    if (glMod) p = (void *)GetProcAddress(glMod, name);
  }
  return p;
}

static inline bool win_gl_load() {
  bool ok = true;
#define WIN_GL_LOAD_ONE(T, name) \
  p_##name = (T)win_gl_proc(#name); \
  if (!p_##name) { \
    fprintf(stderr, "Missing OpenGL function: %s\n", #name); \
    ok = false; \
  }
  WIN_GL_LIST(WIN_GL_LOAD_ONE)
#undef WIN_GL_LOAD_ONE
  return ok;
}
