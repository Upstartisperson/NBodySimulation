#pragma once
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <iostream>
#include "gl_core_3_3.h"
#include <glm/glm.hpp>


struct Particle {   // Particle structure Size 32byte  
    glm::vec3 pos;
    float mass;  
    glm::vec3 vel;
	float E;        // Energy of the particle used to conserve energy during inelastic collisions (E = 0 for disabled particles) resulting energy is expened in the form flashes of light, momentarily increasing paricle emmisivity after colliosns
	glm::vec3 acc;  // Last known Acceleration of the particle, used to update velocity and position
	float oId;      // Octree Id (used to track particle in octree)
};
static_assert(sizeof(Particle) == 48); // Sanity check

struct Inode { 
	UINT32 aId;			// Ancestor Id (set to max int for root node)		// Use to traverse upwards to find parent octnode
	UINT32 lId;			// Left Child Id (set to max int for leaf node)		// Use to find d_child (to find octnode offest) d_leaf = MAX_MORTON_BITS
	UINT32 rId;			// Right Child Id (set to max int for leaf node)	// Use to find d_child (to find octnode offest) d_leaf = MAX_MORTON_BITS
	UINT32 delta;		// Prefix length									// Used to find octnode offset 
	UINT32 mRange[2];	// Range of morton codes in the Inode (inclusive)	// Used to find mRange for octnode
};
static_assert(sizeof(Inode) == 24); // Sanity check

struct Octnode {
	UINT32 children[8];	// MAX for no child, compare with id >= 2^31 only msb need to be checked
	UINT32 mRange[2];	// Range of mcodes in octnode					// Use to calculate COM values using scan on M1 (first moment of mass) and mass of internal nodes 
	glm::vec3 com;		// center of mass of node						// Used in force calculation
	float     mass;		// combined mass								// Used in force caluculation
};
static_assert(sizeof(Octnode) == 56); // Sanity check

struct Mcode {      //Acts as a unique identifier for each particle, also serves as leaf node in Radix-tree
    UINT64 code;    // Morton code 63bits long disregard msb
	UINT32 pId;     // Particle Id [into pbuffI], // final mcode index and pbuffO index refer to the same particle
	UINT32 aId;     // Ancestor Id	// Primally for padding, can be used for debugging; not needed for octree construction or any subsequent operations
};
static_assert(sizeof(Mcode) == 16); // Sanity check

// Data to maintain
UINT32 lCounts[];	// Left counts for each internal node, used to find the number of leaves in each internal node
UINT32 nOffset[];   // Node offset for each internal node, used to find the index of each octnode in the final octree
UINT32 pcount;		// final sorted particle count, used to find the number of active particles in the simulation, useful length of pbuffO (after assined)
UINT32 rootOffset;	// Length of edge connecting root Inode Lchild edge to root Octnode

// Additional Buffers to maintain

//Need buffers for m*x_i, m*y_i, m*z_i, m,  δe (⌊δ_LeftChild / 3⌋ − ⌊δ / 3⌋ + ⌊δ_RightChild / 3⌋ − ⌊δ / 3⌋) to compute parallel prefix sum
//Octnode::UINT32 cMask;		// 4 bytes for child mask (8bits used),  // prolly slower but should test

std::string loadShaderSource(const std::string& filePath);
GLuint compileShader(GLenum type, const std::string& filename);
GLuint linkProgram(std::vector<GLuint>& shaders);


