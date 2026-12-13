#pragma once
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <iostream>
#include "gl_core_4_3.h"
#include <glm/glm.hpp>
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>

#define WORK_GROUP_SIZE 256u
#define SCAN_BLOCK_SIZE 1024u
#define SCAN_MAX_BLOCKS 4096u

struct SimInfo {
	glm::vec4 bounds[2];
	GLuint pnum;
	GLuint octnum;
};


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

struct alignas(16) Octnode {
    glm::vec4 com;     // Center of mass in xyz and total mass in w
    UINT32 mRange[2];  // Inclusive sorted Morton range
    UINT32 childBase;  // Offset into the packed child-index buffer
    UINT32 metadata;   // Bits 0-7: child mask. Bits 8-15: spatial depth.
};
static_assert(sizeof(Octnode) == 32);

struct Mcode {      //Acts as a unique identifier for each particle, also serves as leaf node in Radix-tree
    UINT64 code;    // Morton code 63bits long disregard msb
	UINT32 pId;     // Particle Id [into pbuffI], // final mcode index and pbuffO index refer to the same particle
	UINT32 aId;     // Ancestor Id	// Primally for padding, can be used for debugging; not needed for octree construction or any subsequent operations
};
static_assert(sizeof(Mcode) == 16); // Sanity check

// Data to maintain
extern UINT32 lCounts[];	// Left counts for each internal node, used to find the number of leaves in each internal node
extern UINT32 nOffset[];   // Node offset for each internal node, used to find the index of each octnode in the final octree
extern UINT32 pcount;		// final sorted particle count, used to find the number of active particles in the simulation, useful length of pbuffO (after assined)
extern UINT32 rootOffset;	// Length of edge connecting root Inode Lchild edge to root Octnode

// Additional Buffers to maintain

//Need buffers for m*x_i, m*y_i, m*z_i, m,  δe (⌊δ_LeftChild / 3⌋ − ⌊δ / 3⌋ + ⌊δ_RightChild / 3⌋ − ⌊δ / 3⌋) to compute parallel prefix sum
//Octnode::UINT32 cMask;		// 4 bytes for child mask (8bits used),  // prolly slower but should test

struct DispatchIndirectCommand {
	GLuint num_groups_x;
	GLuint num_groups_y;
	GLuint num_groups_z;
};


struct StorageBuffers {

	//std::array<GLuint, 16> array = {};	// Particle buffers for input and output

	GLuint bufferSize = 0;	// Buffer to store the number of active particles in the simulation, useful length of pbuffO (after assined)
	GLuint particleBuffers[2] = {};
	GLuint aabbBuffer = 0;
	GLuint mortonBuffer[2] = {};
	GLuint inodeBuffer = 0;
	GLuint octnodeBuffer = 0;
	GLuint octChildBuffer = 0;
	GLuint octChildOffsetBuffer = 0;
	GLuint scanDataBuffer = 0;
	GLuint& momentBuffer = scanDataBuffer;

	GLuint scanScratchBuffer = 0;	// Scratch buffer for scan, used to store intermediate results during scan operation	

	//Scratch Buffers for AABB
	GLuint aabbPartial = 0;

	//Scratch Buffers for Morton Sorting
	GLuint radixHist = 0;
	GLuint radixTileOffsets = 0;
	GLuint radixTotals = 0;
	GLuint radixBases = 0;


	StorageBuffers() = default;
	StorageBuffers(const StorageBuffers&) = delete;
	StorageBuffers& operator=(const StorageBuffers&) = delete;

	//GLuint accelerationBuffer = 0;

	~StorageBuffers() {
		glDeleteBuffers(1, &bufferSize);
		glDeleteBuffers(2, particleBuffers);
		glDeleteBuffers(1, &aabbBuffer);
		glDeleteBuffers(2, mortonBuffer);
		glDeleteBuffers(1, &inodeBuffer);
		glDeleteBuffers(1, &octnodeBuffer);
		glDeleteBuffers(1, &octChildBuffer);
		glDeleteBuffers(1, &octChildOffsetBuffer);
		glDeleteBuffers(1, &scanDataBuffer);
		//glDeleteBuffers(1, &momentBuffer);
		glDeleteBuffers(1, &scanScratchBuffer);
		glDeleteBuffers(1, &aabbPartial);
		glDeleteBuffers(1, &radixHist);
		glDeleteBuffers(1, &radixTileOffsets);
		glDeleteBuffers(1, &radixTotals);
		glDeleteBuffers(1, &radixBases);
		//glDeleteBuffers(1, &accelerationBuffer);
	}
	

};

//std::string loadShaderSource(const std::string& filePath);
GLuint compileShaderFile(GLenum type, const std::string& filename);
GLuint linkShaderProgram(std::vector<GLuint>& shaders);

void createBuffer(GLuint& buffer, GLsizeiptr size, const void* data = nullptr);
void bindMainBuffers(const StorageBuffers& buffers, GLuint particleInput, GLuint mortonInput);

void errorCallback(int error, const char* description);
void keyCallback(GLFWwindow* window, int key, int scancode, int action, int mods);
void framebufferSizeCallback(GLFWwindow* window, int width, int height);


