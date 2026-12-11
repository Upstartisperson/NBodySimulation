#pragma once

#include <cstddef>
#include <string>

#include "gl_core_4_3.h"

inline constexpr std::size_t ComputeShaderCount = 22;

const char* const computeShaderFiles[ComputeShaderCount] = {
	"shaders/AABB/aabb_1.comp", "shaders/AABB/aabb_2.comp",																		//[0,1] AABB

	"shaders/Morton/morton.comp",																								//[2] Morton Code

	"shaders/RadixSort/RadixHistogram.comp", "shaders/RadixSort/RadixTilePrefix.comp",									// [3,4] Radix Sort
	"shaders/RadixSort/RadixDigitPrefix.comp", "shaders/RadixSort/RadixScatter.comp",									// [5,6]	Radix Sort

	"shaders/Scan/uintScanBlocks.comp", "shaders/Scan/uintScanBlockSums.comp", "shaders/Scan/uintScanAddOffsets.comp",	// [7,8,9] Scan Uint
	"shaders/Scan/vec4ScanBlocks.comp", "shaders/Scan/vec4ScanBlockSums.comp", "shaders/Scan/vec4ScanAddOffsets.comp",	// [10,11,12] Scan Vec4

	"shaders/Compaction/CalcPredicate.comp", "shaders/Compaction/Merge.comp", "shaders/Compaction/UpdatePnum.comp",		// [13,14,15] Compaction

	"shaders/OctTreeConstruction/InodeConstruction.comp", "shaders/OctTreeConstruction/CalcInodeEdgeLength.comp", "shaders/OctTreeConstruction/BuildOctTree.comp",		// [16,17,18] Octree Construction
	"shaders/OctTreeConstruction/InitMoments.comp", "shaders/OctTreeConstruction/CalcOctMass.comp", // [19,20] Octree moments
	"shaders/Simulation/barnesHutGravity.comp", // [21] Barnes-Hut acceleration
};

GLuint createProgram(GLenum type, const std::string& filename);
GLuint createGraphicsProgram(const std::string& vertexFilename, const std::string& fragmentFilename);
bool hasExtension(const char* name);
bool testGpuInt64();
void printOpenGLCapabilities();
