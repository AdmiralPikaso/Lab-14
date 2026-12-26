#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <GL/gl.h>
#include <cstddef>
#include <cstdint>
#include <stdexcept>
#include <string>

namespace lab14
{
template<class T>
T loadGl(const char* name)
{
    const auto address = wglGetProcAddress(name);
    const auto value = reinterpret_cast<std::uintptr_t>(address);
    if (value <= 3 || value == static_cast<std::uintptr_t>(-1))
        throw std::runtime_error(std::string("OpenGL entry point is unavailable: ") + name);
    return reinterpret_cast<T>(address);
}

inline constexpr GLenum vertexShader = 0x8B31;
inline constexpr GLenum fragmentShader = 0x8B30;
inline constexpr GLenum compileStatus = 0x8B81;
inline constexpr GLenum linkStatus = 0x8B82;
inline constexpr GLenum infoLogLength = 0x8B84;
inline constexpr GLenum arrayBuffer = 0x8892;
inline constexpr GLenum staticDraw = 0x88E4;
inline constexpr GLenum srgb8Alpha8 = 0x8C43;

struct OpenGL
{
#define GL_FUNCTION(result, name, args) \
    using name##Function = result (APIENTRY*) args; \
    name##Function name = loadGl<name##Function>("gl" #name)

    GL_FUNCTION(GLuint, CreateShader, (GLenum));
    GL_FUNCTION(void, ShaderSource, (GLuint, GLsizei, const char* const*, const GLint*));
    GL_FUNCTION(void, CompileShader, (GLuint));
    GL_FUNCTION(void, GetShaderiv, (GLuint, GLenum, GLint*));
    GL_FUNCTION(void, GetShaderInfoLog, (GLuint, GLsizei, GLsizei*, char*));
    GL_FUNCTION(void, DeleteShader, (GLuint));
    GL_FUNCTION(GLuint, CreateProgram, ());
    GL_FUNCTION(void, AttachShader, (GLuint, GLuint));
    GL_FUNCTION(void, LinkProgram, (GLuint));
    GL_FUNCTION(void, GetProgramiv, (GLuint, GLenum, GLint*));
    GL_FUNCTION(void, GetProgramInfoLog, (GLuint, GLsizei, GLsizei*, char*));
    GL_FUNCTION(void, DeleteProgram, (GLuint));
    GL_FUNCTION(void, UseProgram, (GLuint));
    GL_FUNCTION(GLint, GetUniformLocation, (GLuint, const char*));
    GL_FUNCTION(void, Uniform1i, (GLint, GLint));
    GL_FUNCTION(void, Uniform1f, (GLint, GLfloat));
    GL_FUNCTION(void, Uniform3fv, (GLint, GLsizei, const GLfloat*));
    GL_FUNCTION(void, UniformMatrix3fv, (GLint, GLsizei, GLboolean, const GLfloat*));
    GL_FUNCTION(void, UniformMatrix4fv, (GLint, GLsizei, GLboolean, const GLfloat*));
    GL_FUNCTION(void, GenVertexArrays, (GLsizei, GLuint*));
    GL_FUNCTION(void, BindVertexArray, (GLuint));
    GL_FUNCTION(void, DeleteVertexArrays, (GLsizei, const GLuint*));
    GL_FUNCTION(void, GenBuffers, (GLsizei, GLuint*));
    GL_FUNCTION(void, BindBuffer, (GLenum, GLuint));
    GL_FUNCTION(void, BufferData, (GLenum, std::ptrdiff_t, const void*, GLenum));
    GL_FUNCTION(void, DeleteBuffers, (GLsizei, const GLuint*));
    GL_FUNCTION(void, EnableVertexAttribArray, (GLuint));
    GL_FUNCTION(void, VertexAttribPointer, (GLuint, GLint, GLenum, GLboolean, GLsizei, const void*));
    GL_FUNCTION(void, GenerateMipmap, (GLenum));
#undef GL_FUNCTION
};
}
