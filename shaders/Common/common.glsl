#ifndef COMMON_GLSL
#define COMMON_GLSL

#include "SSBOBindings.h"

// Particle data
struct Particle
{
    vec4 mPos; // Particle position [w = mass]
    vec4 eVel; // Particle velocity [w = Energy]
    vec4 acc;  // Particle Acceleration [w = octId]
};

// Binary radix-tree internal node
struct Inode { 
	uint aId;			// Ancestor Id (set to max int for root node)		// Use to traverse upwards to find parent octnode
	uint lId;			// Left Child Id (set to max int for leaf node)		// Use to find d_child (to find octnode offest) d_leaf = MAX_MORTON_BITS
	uint rId;			// Right Child Id (set to max int for leaf node)	// Use to find d_child (to find octnode offest) d_leaf = MAX_MORTON_BITS
	uint delta;			// Prefix length									// Used to find octnode offset 
	uint mRange[2];		// Range of morton codes in the Inode (inclusive)	// Used to find mRange for octnode
};

// Oct-Tree Node
struct Octnode {
    uint children[8];   // Octnode indices, or NO_OCT_CHILD
    uint mRange[2];     // Inclusive range of sorted Morton-code indices
    float com[3];       // Scalar layout matches the host's packed glm::vec3
    float mass;
};

// struct Octnode {
//  	vec4 com ; 			// Center-Of-Mass [w = mass]
// 	uint mRange[2];     // Inclusive range of sorted Morton-code indices
// 	byte children;		// Bit mask representing which child is active [use companion buffer to locate actual octId]
// 	byte depth; 		// Oct-Depth [adjusted depth, leaf = MAX_DEPTH] use this cut single children Octchains, just connect to the next octnode with multiple children or a leaf node.
// };

// Morton Code Dat
struct Mcode {      //Acts as a unique identifier for each particle, also serves as leaf node in Radix-tree
    uvec2 code;   	// Morton code 63bits long disregard msb   [split into 2 32 bit uints]
	uint pId;       // Particle Id [into pbuffI], // final mcode index and pbuffO index refer to the same particle
	uint aId;       // Ancestor Id	// Primally for padding, can be used for debugging; not needed for octree construction or any subsequent operations
};

// Size of buffers
struct BufferSize {
	uint pnum;
	uint onum;
};

// Common constants
#define MORTON_BITS_PER_AXIS 21
#define MORTON_TOTAL_BITS 63
#define OCTREE_MAX_DEPTH 21

// The root parent and leaf children have no internal node index.
const uint NO_INTERNAL_NODE = 0x7fffffffu;
const uint NO_OCT_CHILD = 0xffffffffu;

bool isequal(Mcode a, Mcode b) {
	return (a.code.x == b.code.x) && (a.code.y == b.code.y);
}


#endif
