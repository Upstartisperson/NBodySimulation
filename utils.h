#pragma once
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <iostream>
#include "gl_core_3_3.h"
#include <glm/glm.hpp>


struct Particle {  // Particle structure Size 128bit 16byte  
    glm::vec3 pos;
    float mass;  
    glm::vec3 vel;
	float E;        // Energy of the particle
};

struct Inode { 
    UINT64 prefix;
    UINT32 id;
    INT32  span;  
};

struct Octnode {
	int children[8];  // 4 bytes each child index, 8 children = 32 bytes    || 0  -> 32
	glm::vec3 mpos;   // 4 bytes for each component, total 12 bytes         || 33 -> 44
	float     mass;   // 4 bytes for mass                                   || 45 -> 48
};
static_assert(sizeof(Octnode) == 48);

struct Mcode {
    UINT64 code;
    UINT32 id;
};
static_assert(sizeof(Particle) == 32);

std::string loadShaderSource(const std::string& filePath);
GLuint compileShader(GLenum type, const std::string& filename);
GLuint linkProgram(std::vector<GLuint>& shaders);


