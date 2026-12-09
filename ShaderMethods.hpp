#pragma once

#include <cstddef>
#include <string>

#include "gl_core_4_3.h"

inline constexpr std::size_t ComputeShaderCount = 18;
extern const char* const computeShaderFiles[ComputeShaderCount];

GLuint createProgram(GLenum type, const std::string& filename);
GLuint createGraphicsProgram(const std::string& vertexFilename, const std::string& fragmentFilename);
bool hasExtension(const char* name);
bool testGpuInt64();
void printOpenGLCapabilities();
