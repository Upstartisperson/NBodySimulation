#include "ShaderMethods.hpp"

#include <iostream>
#include <string>
#include <vector>

#include "utils.h"

const char* const computeShaderFiles[ComputeShaderCount] = {
	"shaders/aabb_1.comp", "shaders/aabb_2.comp", "shaders/morton.comp", "shaders/RadixSort/RadixHistogram.comp", 
	"shaders/RadixSort/RadixTilePrefix.comp", "shaders/RadixSort/RadixDigitPrefix.comp", 
	"shaders/RadixSort/RadixScatter.comp", "shaders/merge.comp",
	"shaders/radix_tree_build.comp", "shaders/oct_offsets.comp", "shaders/moments.comp",
	"shaders/octree.comp", "shaders/center_mass.comp", "shaders/gravity.comp",
	"shaders/integrate.comp", "shaders/colors.comp", "shaders/bloom.comp", "shaders/tone_map.comp"
};

GLuint createProgram(GLenum type, const std::string& filename) {
	GLuint shader = compileShaderFile(type, filename);
	std::vector<GLuint> shaders{shader};
	GLuint program = linkShaderProgram(shaders);
	glDeleteShader(shader);
	return program;
}

GLuint createGraphicsProgram(const std::string& vertexFilename, const std::string& fragmentFilename) {
	GLuint vertexShader = compileShaderFile(GL_VERTEX_SHADER, vertexFilename);
	GLuint fragmentShader = compileShaderFile(GL_FRAGMENT_SHADER, fragmentFilename);
	std::vector<GLuint> shaders{vertexShader, fragmentShader};
	GLuint program = linkShaderProgram(shaders);
	glDeleteShader(vertexShader);
	glDeleteShader(fragmentShader);
	return program;
}

bool hasExtension(const char* name) {
	GLint extensionCount = 0;
	glGetIntegerv(GL_NUM_EXTENSIONS, &extensionCount);
	for (GLint i = 0; i < extensionCount; ++i) {
		const char* extension = reinterpret_cast<const char*>(glGetStringi(GL_EXTENSIONS, i));
		if (extension && std::string(extension) == name)
			return true;
	}
	return false;
}

void printOpenGLCapabilities() {
	const auto stringValue = [](GLenum name) {
		const auto* value = glGetString(name);
		return value ? reinterpret_cast<const char*>(value) : "unknown";
	};
	std::cerr << "OpenGL context: " << stringValue(GL_VERSION) << '\n'
			  << "GLSL version: " << stringValue(GL_SHADING_LANGUAGE_VERSION) << '\n'
			  << "OpenGL vendor: " << stringValue(GL_VENDOR) << '\n'
			  << "OpenGL renderer: " << stringValue(GL_RENDERER) << '\n';
}

bool testGpuInt64() {
	if (!hasExtension("GL_ARB_gpu_shader_int64") &&
		!hasExtension("GL_EXT_shader_explicit_arithmetic_types_int64")) {
		printOpenGLCapabilities();
		std::cerr << "[SKIP] GPU int64: no supported 64-bit integer shader extension is exposed by this context.\n";
		return false;
	}
	std::cerr << "[PASS] GPU int64 extension is available.\n";
	return true;
}
