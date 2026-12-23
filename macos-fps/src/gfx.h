// Lets the game draw through OpenGL or Metal: every gl call of the game goes to one of the two, chosen once before the window opens.
// The Metal side (gfx_metal.mm) implements exactly the part of OpenGL that the renderer uses and translates its GLSL when it starts.
#pragma once
#include <OpenGL/gl3.h>
extern bool gMetal;
bool gfxOpen(void *nsview);                  // Metal device, and a layer in the view (nullptr: draw off screen only); false: no Metal
void gfxSize(int w, int h);                  // pixels of framebuffer 0
void gfxPresent();                           // shows framebuffer 0
bool gfxUpscale(GLuint tex, GLuint outFb);   // MetalFX: fills the colour target of outFb with a finished (graded) picture; false: not possible here
double gfxGpuMs();                           // GPU time of the last finished frame, Metal only

decltype(glActiveTexture) mglActiveTexture;
decltype(glAttachShader) mglAttachShader;
decltype(glBeginQuery) mglBeginQuery;
decltype(glBindBuffer) mglBindBuffer;
decltype(glBindBufferBase) mglBindBufferBase;
decltype(glBindFramebuffer) mglBindFramebuffer;
decltype(glBindRenderbuffer) mglBindRenderbuffer;
decltype(glBindTexture) mglBindTexture;
decltype(glBindVertexArray) mglBindVertexArray;
decltype(glBlendFunc) mglBlendFunc;
decltype(glBlendFuncSeparate) mglBlendFuncSeparate;
decltype(glBlitFramebuffer) mglBlitFramebuffer;
decltype(glBufferData) mglBufferData;
decltype(glClear) mglClear;
decltype(glClearColor) mglClearColor;
decltype(glCompileShader) mglCompileShader;
decltype(glCreateProgram) mglCreateProgram;
decltype(glCreateShader) mglCreateShader;
decltype(glDeleteBuffers) mglDeleteBuffers;
decltype(glDeleteFramebuffers) mglDeleteFramebuffers;
decltype(glDeleteRenderbuffers) mglDeleteRenderbuffers;
decltype(glDeleteShader) mglDeleteShader;
decltype(glDeleteTextures) mglDeleteTextures;
decltype(glDeleteVertexArrays) mglDeleteVertexArrays;
decltype(glDepthFunc) mglDepthFunc;
decltype(glDepthMask) mglDepthMask;
decltype(glDisable) mglDisable;
decltype(glDrawArrays) mglDrawArrays;
decltype(glDrawBuffer) mglDrawBuffer;
decltype(glDrawElements) mglDrawElements;
decltype(glDrawElementsInstanced) mglDrawElementsInstanced;
decltype(glEnable) mglEnable;
decltype(glEnableVertexAttribArray) mglEnableVertexAttribArray;
decltype(glEndQuery) mglEndQuery;
decltype(glFinish) mglFinish;
decltype(glFlush) mglFlush;
decltype(glFramebufferRenderbuffer) mglFramebufferRenderbuffer;
decltype(glFramebufferTexture2D) mglFramebufferTexture2D;
decltype(glFramebufferTextureLayer) mglFramebufferTextureLayer;
decltype(glFrontFace) mglFrontFace;
decltype(glGenBuffers) mglGenBuffers;
decltype(glGenFramebuffers) mglGenFramebuffers;
decltype(glGenQueries) mglGenQueries;
decltype(glGenRenderbuffers) mglGenRenderbuffers;
decltype(glGenTextures) mglGenTextures;
decltype(glGenVertexArrays) mglGenVertexArrays;
decltype(glGenerateMipmap) mglGenerateMipmap;
decltype(glGetProgramInfoLog) mglGetProgramInfoLog;
decltype(glGetProgramiv) mglGetProgramiv;
decltype(glGetQueryObjectiv) mglGetQueryObjectiv;
decltype(glGetQueryObjectui64v) mglGetQueryObjectui64v;
decltype(glGetShaderInfoLog) mglGetShaderInfoLog;
decltype(glGetShaderiv) mglGetShaderiv;
decltype(glGetUniformBlockIndex) mglGetUniformBlockIndex;
decltype(glGetUniformLocation) mglGetUniformLocation;
decltype(glLinkProgram) mglLinkProgram;
decltype(glMultiDrawArrays) mglMultiDrawArrays;
decltype(glPixelStorei) mglPixelStorei;
decltype(glPolygonOffset) mglPolygonOffset;
decltype(glReadBuffer) mglReadBuffer;
decltype(glRenderbufferStorageMultisample) mglRenderbufferStorageMultisample;
decltype(glSampleMaski) mglSampleMaski;
decltype(glScissor) mglScissor;
decltype(glShaderSource) mglShaderSource;
decltype(glTexImage2D) mglTexImage2D;
decltype(glTexImage2DMultisample) mglTexImage2DMultisample;
decltype(glTexImage3D) mglTexImage3D;
decltype(glTexParameterf) mglTexParameterf;
decltype(glTexParameteri) mglTexParameteri;
decltype(glTexSubImage2D) mglTexSubImage2D;
decltype(glTexSubImage3D) mglTexSubImage3D;
decltype(glUniform1f) mglUniform1f;
decltype(glUniform1i) mglUniform1i;
decltype(glUniform2f) mglUniform2f;
decltype(glUniform3f) mglUniform3f;
decltype(glUniform4fv) mglUniform4fv;
decltype(glUniformBlockBinding) mglUniformBlockBinding;
decltype(glUniformMatrix4fv) mglUniformMatrix4fv;
decltype(glUseProgram) mglUseProgram;
decltype(glVertexAttrib1f) mglVertexAttrib1f;
decltype(glVertexAttrib4f) mglVertexAttrib4f;
decltype(glVertexAttribDivisor) mglVertexAttribDivisor;
decltype(glVertexAttribPointer) mglVertexAttribPointer;
decltype(glViewport) mglViewport;
decltype(glReadPixels) mglReadPixels;
decltype(glRenderbufferStorage) mglRenderbufferStorage;
#ifndef GFX_IMPL
#define glActiveTexture(...) (gMetal ? mglActiveTexture(__VA_ARGS__) : glActiveTexture(__VA_ARGS__))
#define glAttachShader(...) (gMetal ? mglAttachShader(__VA_ARGS__) : glAttachShader(__VA_ARGS__))
#define glBeginQuery(...) (gMetal ? mglBeginQuery(__VA_ARGS__) : glBeginQuery(__VA_ARGS__))
#define glBindBuffer(...) (gMetal ? mglBindBuffer(__VA_ARGS__) : glBindBuffer(__VA_ARGS__))
#define glBindBufferBase(...) (gMetal ? mglBindBufferBase(__VA_ARGS__) : glBindBufferBase(__VA_ARGS__))
#define glBindFramebuffer(...) (gMetal ? mglBindFramebuffer(__VA_ARGS__) : glBindFramebuffer(__VA_ARGS__))
#define glBindRenderbuffer(...) (gMetal ? mglBindRenderbuffer(__VA_ARGS__) : glBindRenderbuffer(__VA_ARGS__))
#define glBindTexture(...) (gMetal ? mglBindTexture(__VA_ARGS__) : glBindTexture(__VA_ARGS__))
#define glBindVertexArray(...) (gMetal ? mglBindVertexArray(__VA_ARGS__) : glBindVertexArray(__VA_ARGS__))
#define glBlendFunc(...) (gMetal ? mglBlendFunc(__VA_ARGS__) : glBlendFunc(__VA_ARGS__))
#define glBlendFuncSeparate(...) (gMetal ? mglBlendFuncSeparate(__VA_ARGS__) : glBlendFuncSeparate(__VA_ARGS__))
#define glBlitFramebuffer(...) (gMetal ? mglBlitFramebuffer(__VA_ARGS__) : glBlitFramebuffer(__VA_ARGS__))
#define glBufferData(...) (gMetal ? mglBufferData(__VA_ARGS__) : glBufferData(__VA_ARGS__))
#define glClear(...) (gMetal ? mglClear(__VA_ARGS__) : glClear(__VA_ARGS__))
#define glClearColor(...) (gMetal ? mglClearColor(__VA_ARGS__) : glClearColor(__VA_ARGS__))
#define glCompileShader(...) (gMetal ? mglCompileShader(__VA_ARGS__) : glCompileShader(__VA_ARGS__))
#define glCreateProgram(...) (gMetal ? mglCreateProgram(__VA_ARGS__) : glCreateProgram(__VA_ARGS__))
#define glCreateShader(...) (gMetal ? mglCreateShader(__VA_ARGS__) : glCreateShader(__VA_ARGS__))
#define glDeleteBuffers(...) (gMetal ? mglDeleteBuffers(__VA_ARGS__) : glDeleteBuffers(__VA_ARGS__))
#define glDeleteFramebuffers(...) (gMetal ? mglDeleteFramebuffers(__VA_ARGS__) : glDeleteFramebuffers(__VA_ARGS__))
#define glDeleteRenderbuffers(...) (gMetal ? mglDeleteRenderbuffers(__VA_ARGS__) : glDeleteRenderbuffers(__VA_ARGS__))
#define glDeleteShader(...) (gMetal ? mglDeleteShader(__VA_ARGS__) : glDeleteShader(__VA_ARGS__))
#define glDeleteTextures(...) (gMetal ? mglDeleteTextures(__VA_ARGS__) : glDeleteTextures(__VA_ARGS__))
#define glDeleteVertexArrays(...) (gMetal ? mglDeleteVertexArrays(__VA_ARGS__) : glDeleteVertexArrays(__VA_ARGS__))
#define glDepthFunc(...) (gMetal ? mglDepthFunc(__VA_ARGS__) : glDepthFunc(__VA_ARGS__))
#define glDepthMask(...) (gMetal ? mglDepthMask(__VA_ARGS__) : glDepthMask(__VA_ARGS__))
#define glDisable(...) (gMetal ? mglDisable(__VA_ARGS__) : glDisable(__VA_ARGS__))
#define glDrawArrays(...) (gMetal ? mglDrawArrays(__VA_ARGS__) : glDrawArrays(__VA_ARGS__))
#define glDrawBuffer(...) (gMetal ? mglDrawBuffer(__VA_ARGS__) : glDrawBuffer(__VA_ARGS__))
#define glDrawElements(...) (gMetal ? mglDrawElements(__VA_ARGS__) : glDrawElements(__VA_ARGS__))
#define glDrawElementsInstanced(...) (gMetal ? mglDrawElementsInstanced(__VA_ARGS__) : glDrawElementsInstanced(__VA_ARGS__))
#define glEnable(...) (gMetal ? mglEnable(__VA_ARGS__) : glEnable(__VA_ARGS__))
#define glEnableVertexAttribArray(...) (gMetal ? mglEnableVertexAttribArray(__VA_ARGS__) : glEnableVertexAttribArray(__VA_ARGS__))
#define glEndQuery(...) (gMetal ? mglEndQuery(__VA_ARGS__) : glEndQuery(__VA_ARGS__))
#define glFinish(...) (gMetal ? mglFinish(__VA_ARGS__) : glFinish(__VA_ARGS__))
#define glFlush(...) (gMetal ? mglFlush(__VA_ARGS__) : glFlush(__VA_ARGS__))
#define glFramebufferRenderbuffer(...) (gMetal ? mglFramebufferRenderbuffer(__VA_ARGS__) : glFramebufferRenderbuffer(__VA_ARGS__))
#define glFramebufferTexture2D(...) (gMetal ? mglFramebufferTexture2D(__VA_ARGS__) : glFramebufferTexture2D(__VA_ARGS__))
#define glFramebufferTextureLayer(...) (gMetal ? mglFramebufferTextureLayer(__VA_ARGS__) : glFramebufferTextureLayer(__VA_ARGS__))
#define glFrontFace(...) (gMetal ? mglFrontFace(__VA_ARGS__) : glFrontFace(__VA_ARGS__))
#define glGenBuffers(...) (gMetal ? mglGenBuffers(__VA_ARGS__) : glGenBuffers(__VA_ARGS__))
#define glGenFramebuffers(...) (gMetal ? mglGenFramebuffers(__VA_ARGS__) : glGenFramebuffers(__VA_ARGS__))
#define glGenQueries(...) (gMetal ? mglGenQueries(__VA_ARGS__) : glGenQueries(__VA_ARGS__))
#define glGenRenderbuffers(...) (gMetal ? mglGenRenderbuffers(__VA_ARGS__) : glGenRenderbuffers(__VA_ARGS__))
#define glGenTextures(...) (gMetal ? mglGenTextures(__VA_ARGS__) : glGenTextures(__VA_ARGS__))
#define glGenVertexArrays(...) (gMetal ? mglGenVertexArrays(__VA_ARGS__) : glGenVertexArrays(__VA_ARGS__))
#define glGenerateMipmap(...) (gMetal ? mglGenerateMipmap(__VA_ARGS__) : glGenerateMipmap(__VA_ARGS__))
#define glGetProgramInfoLog(...) (gMetal ? mglGetProgramInfoLog(__VA_ARGS__) : glGetProgramInfoLog(__VA_ARGS__))
#define glGetProgramiv(...) (gMetal ? mglGetProgramiv(__VA_ARGS__) : glGetProgramiv(__VA_ARGS__))
#define glGetQueryObjectiv(...) (gMetal ? mglGetQueryObjectiv(__VA_ARGS__) : glGetQueryObjectiv(__VA_ARGS__))
#define glGetQueryObjectui64v(...) (gMetal ? mglGetQueryObjectui64v(__VA_ARGS__) : glGetQueryObjectui64v(__VA_ARGS__))
#define glGetShaderInfoLog(...) (gMetal ? mglGetShaderInfoLog(__VA_ARGS__) : glGetShaderInfoLog(__VA_ARGS__))
#define glGetShaderiv(...) (gMetal ? mglGetShaderiv(__VA_ARGS__) : glGetShaderiv(__VA_ARGS__))
#define glGetUniformBlockIndex(...) (gMetal ? mglGetUniformBlockIndex(__VA_ARGS__) : glGetUniformBlockIndex(__VA_ARGS__))
#define glGetUniformLocation(...) (gMetal ? mglGetUniformLocation(__VA_ARGS__) : glGetUniformLocation(__VA_ARGS__))
#define glLinkProgram(...) (gMetal ? mglLinkProgram(__VA_ARGS__) : glLinkProgram(__VA_ARGS__))
#define glMultiDrawArrays(...) (gMetal ? mglMultiDrawArrays(__VA_ARGS__) : glMultiDrawArrays(__VA_ARGS__))
#define glPixelStorei(...) (gMetal ? mglPixelStorei(__VA_ARGS__) : glPixelStorei(__VA_ARGS__))
#define glPolygonOffset(...) (gMetal ? mglPolygonOffset(__VA_ARGS__) : glPolygonOffset(__VA_ARGS__))
#define glReadBuffer(...) (gMetal ? mglReadBuffer(__VA_ARGS__) : glReadBuffer(__VA_ARGS__))
#define glRenderbufferStorageMultisample(...) (gMetal ? mglRenderbufferStorageMultisample(__VA_ARGS__) : glRenderbufferStorageMultisample(__VA_ARGS__))
#define glSampleMaski(...) (gMetal ? mglSampleMaski(__VA_ARGS__) : glSampleMaski(__VA_ARGS__))
#define glScissor(...) (gMetal ? mglScissor(__VA_ARGS__) : glScissor(__VA_ARGS__))
#define glShaderSource(...) (gMetal ? mglShaderSource(__VA_ARGS__) : glShaderSource(__VA_ARGS__))
#define glTexImage2D(...) (gMetal ? mglTexImage2D(__VA_ARGS__) : glTexImage2D(__VA_ARGS__))
#define glTexImage2DMultisample(...) (gMetal ? mglTexImage2DMultisample(__VA_ARGS__) : glTexImage2DMultisample(__VA_ARGS__))
#define glTexImage3D(...) (gMetal ? mglTexImage3D(__VA_ARGS__) : glTexImage3D(__VA_ARGS__))
#define glTexParameterf(...) (gMetal ? mglTexParameterf(__VA_ARGS__) : glTexParameterf(__VA_ARGS__))
#define glTexParameteri(...) (gMetal ? mglTexParameteri(__VA_ARGS__) : glTexParameteri(__VA_ARGS__))
#define glTexSubImage2D(...) (gMetal ? mglTexSubImage2D(__VA_ARGS__) : glTexSubImage2D(__VA_ARGS__))
#define glTexSubImage3D(...) (gMetal ? mglTexSubImage3D(__VA_ARGS__) : glTexSubImage3D(__VA_ARGS__))
#define glUniform1f(...) (gMetal ? mglUniform1f(__VA_ARGS__) : glUniform1f(__VA_ARGS__))
#define glUniform1i(...) (gMetal ? mglUniform1i(__VA_ARGS__) : glUniform1i(__VA_ARGS__))
#define glUniform2f(...) (gMetal ? mglUniform2f(__VA_ARGS__) : glUniform2f(__VA_ARGS__))
#define glUniform3f(...) (gMetal ? mglUniform3f(__VA_ARGS__) : glUniform3f(__VA_ARGS__))
#define glUniform4fv(...) (gMetal ? mglUniform4fv(__VA_ARGS__) : glUniform4fv(__VA_ARGS__))
#define glUniformBlockBinding(...) (gMetal ? mglUniformBlockBinding(__VA_ARGS__) : glUniformBlockBinding(__VA_ARGS__))
#define glUniformMatrix4fv(...) (gMetal ? mglUniformMatrix4fv(__VA_ARGS__) : glUniformMatrix4fv(__VA_ARGS__))
#define glUseProgram(...) (gMetal ? mglUseProgram(__VA_ARGS__) : glUseProgram(__VA_ARGS__))
#define glVertexAttrib1f(...) (gMetal ? mglVertexAttrib1f(__VA_ARGS__) : glVertexAttrib1f(__VA_ARGS__))
#define glVertexAttrib4f(...) (gMetal ? mglVertexAttrib4f(__VA_ARGS__) : glVertexAttrib4f(__VA_ARGS__))
#define glVertexAttribDivisor(...) (gMetal ? mglVertexAttribDivisor(__VA_ARGS__) : glVertexAttribDivisor(__VA_ARGS__))
#define glVertexAttribPointer(...) (gMetal ? mglVertexAttribPointer(__VA_ARGS__) : glVertexAttribPointer(__VA_ARGS__))
#define glViewport(...) (gMetal ? mglViewport(__VA_ARGS__) : glViewport(__VA_ARGS__))
#define glReadPixels(...) (gMetal ? mglReadPixels(__VA_ARGS__) : glReadPixels(__VA_ARGS__))
#define glRenderbufferStorage(...) (gMetal ? mglRenderbufferStorage(__VA_ARGS__) : glRenderbufferStorage(__VA_ARGS__))
#endif
