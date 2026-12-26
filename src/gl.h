#pragma once
#include <cstdio>
#include <cstdlib>
#include <algorithm>
#ifdef __ANDROID__
#include <EGL/egl.h>
#include <GLES3/gl32.h>
#include <GLES2/gl2ext.h>
#include <android/log.h>
#include <unistd.h>
#include <cstdarg>
static int gLogFd=-1;
__attribute__((format(printf,1,2))) static void LOG(const char*f,...){char b[4096];va_list a;va_start(a,f);int n=vsnprintf(b,sizeof b-1,f,a);va_end(a);__android_log_write(ANDROID_LOG_INFO,"YieldPoint",b);if(gLogFd>=0&&n>0){n=std::min<int>(n,sizeof b-2);b[n]='\n';(void)!write(gLogFd,b,n+1);}}
#else
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#undef near
#undef far
#include <GL/gl.h>
#include <cstddef>
#define LOG(...) (printf(__VA_ARGS__),puts(""),fflush(stdout))
typedef char GLchar;typedef ptrdiff_t GLsizeiptr;typedef ptrdiff_t GLintptr;
#define GLFUNCS(X) X(GLuint,CreateShader,(GLenum))X(void,ShaderSource,(GLuint,GLsizei,const GLchar*const*,const GLint*))X(void,CompileShader,(GLuint))X(void,GetShaderiv,(GLuint,GLenum,GLint*))X(void,GetShaderInfoLog,(GLuint,GLsizei,GLsizei*,GLchar*))\
X(GLuint,CreateProgram,())X(void,AttachShader,(GLuint,GLuint))X(void,LinkProgram,(GLuint))X(void,GetProgramiv,(GLuint,GLenum,GLint*))X(void,GetProgramInfoLog,(GLuint,GLsizei,GLsizei*,GLchar*))X(void,UseProgram,(GLuint))\
X(GLint,GetUniformLocation,(GLuint,const GLchar*))X(void,Uniform1i,(GLint,GLint))X(void,Uniform1f,(GLint,GLfloat))X(void,Uniform3f,(GLint,GLfloat,GLfloat,GLfloat))X(void,Uniform4f,(GLint,GLfloat,GLfloat,GLfloat,GLfloat))X(GLuint,GetUniformBlockIndex,(GLuint,const GLchar*))X(void,UniformBlockBinding,(GLuint,GLuint,GLuint))\
X(void,GenBuffers,(GLsizei,GLuint*))X(void,BindBuffer,(GLenum,GLuint))X(void,BufferData,(GLenum,GLsizeiptr,const void*,GLenum))X(void,BufferSubData,(GLenum,GLintptr,GLsizeiptr,const void*))X(void,BindBufferBase,(GLenum,GLuint,GLuint))X(void,BindBufferRange,(GLenum,GLuint,GLuint,GLintptr,GLsizeiptr))\
X(void,GenVertexArrays,(GLsizei,GLuint*))X(void,BindVertexArray,(GLuint))X(void,EnableVertexAttribArray,(GLuint))X(void,VertexAttribPointer,(GLuint,GLint,GLenum,GLboolean,GLsizei,const void*))X(void,VertexAttribIPointer,(GLuint,GLint,GLenum,GLsizei,const void*))X(void,VertexAttribDivisor,(GLuint,GLuint))\
X(void,DrawElementsInstanced,(GLenum,GLsizei,GLenum,const void*,GLsizei))X(void,ActiveTexture,(GLenum))X(void,GenerateMipmap,(GLenum))X(void,GenFramebuffers,(GLsizei,GLuint*))X(void,BindFramebuffer,(GLenum,GLuint))X(void,FramebufferTexture2D,(GLenum,GLenum,GLenum,GLuint,GLint))X(GLenum,CheckFramebufferStatus,(GLenum))\
X(void,GenRenderbuffers,(GLsizei,GLuint*))X(void,BindRenderbuffer,(GLenum,GLuint))X(void,RenderbufferStorageMultisample,(GLenum,GLsizei,GLenum,GLsizei,GLsizei))X(void,FramebufferRenderbuffer,(GLenum,GLenum,GLenum,GLuint))X(void,RenderbufferStorage,(GLenum,GLenum,GLsizei,GLsizei))X(void,TexSubImage3D,(GLenum,GLint,GLint,GLint,GLint,GLsizei,GLsizei,GLsizei,GLenum,GLenum,const void*))X(void,TexImage3D,(GLenum,GLint,GLint,GLsizei,GLsizei,GLsizei,GLint,GLenum,GLenum,const void*))X(void,InvalidateFramebuffer,(GLenum,GLsizei,const GLenum*))X(void,BlitFramebuffer,(GLint,GLint,GLint,GLint,GLint,GLint,GLint,GLint,GLbitfield,GLenum))
#define X(r,n,a) static r(APIENTRY*gl##n)a;
GLFUNCS(X)
#undef X
static void loadGL(){
#define X(r,n,a) gl##n=(r(APIENTRY*)a)wglGetProcAddress("gl" #n);if(!gl##n){printf("missing gl" #n "\n");exit(1);}
GLFUNCS(X)
#undef X
}
enum{GL_TEXTURE_CUBE_MAP=0x8513,GL_TEXTURE_CUBE_MAP_POSITIVE_X=0x8515,GL_RG8=0x822B,GL_ARRAY_BUFFER=0x8892,GL_TEXTURE_2D_ARRAY=0x8C1A,GL_ELEMENT_ARRAY_BUFFER=0x8893,GL_UNIFORM_BUFFER=0x8A11,GL_STATIC_DRAW=0x88E4,GL_STREAM_DRAW=0x88E0,GL_VERTEX_SHADER=0x8B31,GL_FRAGMENT_SHADER=0x8B30,GL_COMPILE_STATUS=0x8B81,GL_LINK_STATUS=0x8B82,GL_TEXTURE0=0x84C0,GL_CLAMP_TO_EDGE=0x812F,GL_DEPTH_COMPONENT24=0x81A6,GL_DEPTH_COMPONENT16=0x81A5,GL_DEPTH_ATTACHMENT=0x8D00,GL_COLOR_ATTACHMENT0=0x8CE0,GL_FRAMEBUFFER=0x8D40,GL_READ_FRAMEBUFFER=0x8CA8,GL_DRAW_FRAMEBUFFER=0x8CA9,GL_RENDERBUFFER=0x8D41,GL_TEXTURE_COMPARE_MODE=0x884C,GL_COMPARE_REF_TO_TEXTURE=0x884E,GL_TEXTURE_COMPARE_FUNC=0x884D,GL_RG16F=0x822F,GL_RG=0x8227,GL_R8=0x8229,GL_SRGB8_ALPHA8=0x8C43,GL_FRAMEBUFFER_SRGB=0x8DB9,GL_SAMPLE_ALPHA_TO_COVERAGE=0x809E,GL_MULTISAMPLE=0x809D,GL_FRAMEBUFFER_COMPLETE=0x8CD5,GL_TEXTURE_MAX_ANISOTROPY_EXT=0x84FE};
#endif
