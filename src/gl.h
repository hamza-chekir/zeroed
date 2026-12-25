// The handful of OpenGL 3.3 functions the game uses, loaded through SDL.
#pragma once
#include <SDL3/SDL_opengl.h>
#define GL_LIST(X) X(PFNGLCREATESHADERPROC, glCreateShader) X(PFNGLSHADERSOURCEPROC, glShaderSource) X(PFNGLCOMPILESHADERPROC, glCompileShader) X(PFNGLGETSHADERIVPROC, glGetShaderiv) X(PFNGLGETSHADERINFOLOGPROC, glGetShaderInfoLog) \
  X(PFNGLCREATEPROGRAMPROC, glCreateProgram) X(PFNGLATTACHSHADERPROC, glAttachShader) X(PFNGLLINKPROGRAMPROC, glLinkProgram) X(PFNGLGETPROGRAMIVPROC, glGetProgramiv) X(PFNGLGETPROGRAMINFOLOGPROC, glGetProgramInfoLog) X(PFNGLUSEPROGRAMPROC, glUseProgram) \
  X(PFNGLGETUNIFORMLOCATIONPROC, glGetUniformLocation) X(PFNGLUNIFORM1FPROC, glUniform1f) X(PFNGLUNIFORM1IPROC, glUniform1i) X(PFNGLUNIFORM2FPROC, glUniform2f) X(PFNGLUNIFORM3FPROC, glUniform3f) X(PFNGLUNIFORM3FVPROC, glUniform3fv) X(PFNGLUNIFORM4FPROC, glUniform4f) X(PFNGLUNIFORMMATRIX3FVPROC, glUniformMatrix3fv) \
  X(PFNGLGENVERTEXARRAYSPROC, glGenVertexArrays) X(PFNGLBINDVERTEXARRAYPROC, glBindVertexArray) X(PFNGLGENBUFFERSPROC, glGenBuffers) X(PFNGLBINDBUFFERPROC, glBindBuffer) X(PFNGLBUFFERDATAPROC, glBufferData) X(PFNGLBUFFERSUBDATAPROC, glBufferSubData) \
  X(PFNGLVERTEXATTRIBPOINTERPROC, glVertexAttribPointer) X(PFNGLENABLEVERTEXATTRIBARRAYPROC, glEnableVertexAttribArray) X(PFNGLVERTEXATTRIBDIVISORPROC, glVertexAttribDivisor) X(PFNGLDRAWARRAYSINSTANCEDPROC, glDrawArraysInstanced) \
  X(PFNGLGENERATEMIPMAPPROC, glGenerateMipmap) X(PFNGLGENFRAMEBUFFERSPROC, glGenFramebuffers) X(PFNGLBINDFRAMEBUFFERPROC, glBindFramebuffer) X(PFNGLFRAMEBUFFERTEXTURE2DPROC, glFramebufferTexture2D) X(PFNGLBLITFRAMEBUFFERPROC, glBlitFramebuffer) \
  X(PFNGLFENCESYNCPROC, glFenceSync) X(PFNGLCLIENTWAITSYNCPROC, glClientWaitSync) X(PFNGLDELETESYNCPROC, glDeleteSync)
// The oldest functions too, so the program does not depend on one particular libGL
#define GL_OLD(Y) Y(glViewport) Y(glClearColor) Y(glClear) Y(glPixelStorei) Y(glReadPixels) Y(glGetString) Y(glBindTexture) Y(glEnable) Y(glDisable) Y(glBlendFunc) Y(glDrawArrays) Y(glGenTextures) Y(glTexImage2D) Y(glTexSubImage2D) Y(glTexParameteri) Y(glTexParameterf) Y(glScissor)
#define Y(n) extern decltype(&::n) z_##n;
GL_OLD(Y)
#undef Y
#define X(T, n) extern T z_##n;
GL_LIST(X)
#undef X
#define glCreateShader z_glCreateShader
#define glShaderSource z_glShaderSource
#define glCompileShader z_glCompileShader
#define glGetShaderiv z_glGetShaderiv
#define glGetShaderInfoLog z_glGetShaderInfoLog
#define glCreateProgram z_glCreateProgram
#define glAttachShader z_glAttachShader
#define glLinkProgram z_glLinkProgram
#define glGetProgramiv z_glGetProgramiv
#define glGetProgramInfoLog z_glGetProgramInfoLog
#define glUseProgram z_glUseProgram
#define glGetUniformLocation z_glGetUniformLocation
#define glUniform1f z_glUniform1f
#define glUniform1i z_glUniform1i
#define glUniform2f z_glUniform2f
#define glUniform3f z_glUniform3f
#define glUniform3fv z_glUniform3fv
#define glUniform4f z_glUniform4f
#define glUniformMatrix3fv z_glUniformMatrix3fv
#define glGenVertexArrays z_glGenVertexArrays
#define glBindVertexArray z_glBindVertexArray
#define glGenBuffers z_glGenBuffers
#define glBindBuffer z_glBindBuffer
#define glBufferData z_glBufferData
#define glBufferSubData z_glBufferSubData
#define glVertexAttribPointer z_glVertexAttribPointer
#define glEnableVertexAttribArray z_glEnableVertexAttribArray
#define glVertexAttribDivisor z_glVertexAttribDivisor
#define glDrawArraysInstanced z_glDrawArraysInstanced
#define glGenerateMipmap z_glGenerateMipmap
#define glGenFramebuffers z_glGenFramebuffers
#define glBindFramebuffer z_glBindFramebuffer
#define glFramebufferTexture2D z_glFramebufferTexture2D
#define glBlitFramebuffer z_glBlitFramebuffer
#define glFenceSync z_glFenceSync
#define glClientWaitSync z_glClientWaitSync
#define glDeleteSync z_glDeleteSync
#define glViewport z_glViewport
#define glClearColor z_glClearColor
#define glClear z_glClear
#define glPixelStorei z_glPixelStorei
#define glReadPixels z_glReadPixels
#define glGetString z_glGetString
#define glBindTexture z_glBindTexture
#define glEnable z_glEnable
#define glDisable z_glDisable
#define glBlendFunc z_glBlendFunc
#define glDrawArrays z_glDrawArrays
#define glGenTextures z_glGenTextures
#define glTexImage2D z_glTexImage2D
#define glTexSubImage2D z_glTexSubImage2D
#define glTexParameteri z_glTexParameteri
#define glTexParameterf z_glTexParameterf
#define glScissor z_glScissor
bool loadGl();
GLuint makeProgram(const char* name, const char* vs, const char* fs);
