#pragma once
#include <GLES3/gl3.h>
#include <EGL/egl.h>
#include <jni.h>
namespace driver {
#define GL_ENTRY(name) extern decltype(&::name) name;
#include "gl_calls.inc"
#undef GL_ENTRY
bool attach(JNIEnv*, jobject, bool, int&, int&);
void detach();
bool present();
bool vulkan();
}
#ifndef GRID_DRIVER_IMPLEMENTATION
// Only redirect the game's calls, never those made internally by Android.
#define glActiveTexture driver::glActiveTexture
#define glAttachShader driver::glAttachShader
#define glBindBuffer driver::glBindBuffer
#define glBindBufferBase driver::glBindBufferBase
#define glBindFramebuffer driver::glBindFramebuffer
#define glBindRenderbuffer driver::glBindRenderbuffer
#define glBindTexture driver::glBindTexture
#define glBindVertexArray driver::glBindVertexArray
#define glBlendFunc driver::glBlendFunc
#define glBlendFuncSeparate driver::glBlendFuncSeparate
#define glCheckFramebufferStatus driver::glCheckFramebufferStatus
#define glBufferData driver::glBufferData
#define glClear driver::glClear
#define glClearColor driver::glClearColor
#define glCompileShader driver::glCompileShader
#define glCreateProgram driver::glCreateProgram
#define glCreateShader driver::glCreateShader
#define glDeleteBuffers driver::glDeleteBuffers
#define glDeleteFramebuffers driver::glDeleteFramebuffers
#define glDeleteRenderbuffers driver::glDeleteRenderbuffers
#define glDeleteShader driver::glDeleteShader
#define glDeleteTextures driver::glDeleteTextures
#define glDeleteVertexArrays driver::glDeleteVertexArrays
#define glDepthFunc driver::glDepthFunc
#define glDepthMask driver::glDepthMask
#define glDisable driver::glDisable
#define glDrawArrays driver::glDrawArrays
#define glDrawBuffers driver::glDrawBuffers
#define glDrawElements driver::glDrawElements
#define glDrawElementsInstanced driver::glDrawElementsInstanced
#define glEnable driver::glEnable
#define glEnableVertexAttribArray driver::glEnableVertexAttribArray
#define glFinish driver::glFinish
#define glFramebufferRenderbuffer driver::glFramebufferRenderbuffer
#define glFramebufferTexture2D driver::glFramebufferTexture2D
#define glFramebufferTextureLayer driver::glFramebufferTextureLayer
#define glFrontFace driver::glFrontFace
#define glGenBuffers driver::glGenBuffers
#define glGenFramebuffers driver::glGenFramebuffers
#define glGenRenderbuffers driver::glGenRenderbuffers
#define glGenTextures driver::glGenTextures
#define glGenVertexArrays driver::glGenVertexArrays
#define glGenerateMipmap driver::glGenerateMipmap
#define glGetError driver::glGetError
#define glGetProgramInfoLog driver::glGetProgramInfoLog
#define glGetProgramiv driver::glGetProgramiv
#define glGetShaderInfoLog driver::glGetShaderInfoLog
#define glGetShaderiv driver::glGetShaderiv
#define glGetString driver::glGetString
#define glGetUniformBlockIndex driver::glGetUniformBlockIndex
#define glGetUniformLocation driver::glGetUniformLocation
#define glLinkProgram driver::glLinkProgram
#define glPixelStorei driver::glPixelStorei
#define glPolygonOffset driver::glPolygonOffset
#define glReadBuffer driver::glReadBuffer
#define glRenderbufferStorage driver::glRenderbufferStorage
#define glScissor driver::glScissor
#define glShaderSource driver::glShaderSource
#define glTexImage2D driver::glTexImage2D
#define glTexImage3D driver::glTexImage3D
#define glTexParameteri driver::glTexParameteri
#define glTexSubImage2D driver::glTexSubImage2D
#define glTexSubImage3D driver::glTexSubImage3D
#define glUniform1f driver::glUniform1f
#define glUniform1i driver::glUniform1i
#define glUniform2f driver::glUniform2f
#define glUniform3f driver::glUniform3f
#define glUniform4fv driver::glUniform4fv
#define glUniformBlockBinding driver::glUniformBlockBinding
#define glUniformMatrix4fv driver::glUniformMatrix4fv
#define glUseProgram driver::glUseProgram
#define glVertexAttrib1f driver::glVertexAttrib1f
#define glVertexAttrib4f driver::glVertexAttrib4f
#define glVertexAttribDivisor driver::glVertexAttribDivisor
#define glVertexAttribPointer driver::glVertexAttribPointer
#define glViewport driver::glViewport
#endif
