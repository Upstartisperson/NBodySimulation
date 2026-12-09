#ifndef COMMON_GLSL
#define COMMON_GLSL

#include "SSBOBindings.h"

// -----------------------------------------
// Particle data
// -----------------------------------------

struct Particle
{
    vec4 mPos; // Particle position [w = mass]
    vec4 eVel; // Particle velocity [w = Energy]
    vec4 acc;  // Particle Acceleration [w = octId]
};

// -----------------------------------------
// Binary radix-tree internal node
// -----------------------------------------

struct Inode { 
	uint aId;			// Ancestor Id (set to max int for root node)		// Use to traverse upwards to find parent octnode
	uint lId;			// Left Child Id (set to max int for leaf node)		// Use to find d_child (to find octnode offest) d_leaf = MAX_MORTON_BITS
	uint rId;			// Right Child Id (set to max int for leaf node)	// Use to find d_child (to find octnode offest) d_leaf = MAX_MORTON_BITS
	uint delta;		// Prefix length									// Used to find octnode offset 
	uint mRange[2];	// Range of morton codes in the Inode (inclusive)	// Used to find mRange for octnode
};

// -----------------------------------------
// Oct-Tree Node
// -----------------------------------------

struct Octnode {
	uint children[8];	// MAX for no child, compare with id >= 2^31 only msb need to be checked
	uint mRange[2];	// Range of mcodes in octnode					// Use to calculate COM values using scan on M1 (first moment of mass) and mass of internal nodes 
	vec4 mCOM;		// center of mass of node [w = mass]						// Used in force calculation
};

// -----------------------------------------
// Morton Code Dat
// -----------------------------------------

struct Mcode {      //Acts as a unique identifier for each particle, also serves as leaf node in Radix-tree
    uvec2 code;   // Morton code 63bits long disregard msb   [split into 2 32 bit uints]
	uint pId;       // Particle Id [into pbuffI], // final mcode index and pbuffO index refer to the same particle
	uint aId;       // Ancestor Id	// Primally for padding, can be used for debugging; not needed for octree construction or any subsequent operations
};

// -----------------------------------------
// Common constants
// -----------------------------------------

#define MORTON_BITS_PER_AXIS 21
#define MORTON_TOTAL_BITS 63
#define OCTREE_MAX_DEPTH 21


#endif