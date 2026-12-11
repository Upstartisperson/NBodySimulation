//#pragma once
//#include <vector>
//#include <array>
//
//#include "utils.h"
//
//#include "ShaderMethods.hpp"
//#include "shaders/Common/SSBOBindings.h"
//
//class OctBuilder
//{
//	struct ScanPrograms {
//		GLuint blocks;
//		GLuint blockSums;
//		GLuint addOffsets;
//	};
//
//	GLuint vertexArray = 0;
//	GLuint pInput = 0; // Index of the current input particle buffer (0 or 1)
//	GLuint mInput = 0; // Index of the current input morton buffer (0 or 1)
//
//	GLuint computePrograms[ComputeShaderCount] = {};
//
//	int pnum = 0;
//	int aabbPartialNum = 0;
//	GLuint octnodeCapacity = 1;
//	GLint octreeLinkPassLocation = -1;
//
//public:
//	StorageBuffers buffers;
//	ScanPrograms scanUint;
//	ScanPrograms scanVec4;
//
//	OctBuilder();
//	StorageBuffers init(const std::vector<Particle>& particles);
//	GLuint build(int step = -1);
//
//private:
//	void buildAABB();
//	void buildMorton();
//	void sortMorton();
//	void mergeParticles();
//	void buildOctree();
//public:
//
//	void exclusiveScanInPlace(GLuint dataBuffer, GLuint scratchBuffer, GLuint elementCount, const ScanPrograms& programs);
//
//private:
//	// Swaps input and output particle buffers, ensuring that layout 0 is always the input particle buffer and layout 1 is always the output particle buffer
//	void swapPointBuffers();
//	void swapMortonBuffers();
//};
//
//#pragma once
