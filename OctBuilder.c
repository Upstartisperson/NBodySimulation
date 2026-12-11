#pragma once
#include <vector>
#include <array>

#include "utils.h"
#include "ShaderMethods.hpp"


class OctBuilder
{
private: 

	static constexpr GLuint AABBWorkgroupSize = 256;
	static constexpr GLuint workGroupSize = 256;
	static constexpr GLuint SCAN_BLOCK_SIZE = 1024u;
	static constexpr GLuint SCAN_MAX_BLOCKS = 4096u;

	struct ScanPrograms {
		GLuint blocks;
		GLuint blockSums;
		GLuint addOffsets;
	};

	

	
	GLuint vertexArray = 0;
	GLuint pInput = 0; // Index of the current input particle buffer (0 or 1)
	GLuint mInput = 0; // Index of the current input morton buffer (0 or 1)
	
	GLuint computePrograms[ComputeShaderCount] = {};

	int pnum = 0;
	int aabbPartialNum = 0;

public:
	StorageBuffers buffers;
	ScanPrograms scanUint;
	ScanPrograms scanVec4;
	
	OctBuilder() {
		for (std::size_t i = 0; i < ComputeShaderCount; ++i) {
			computePrograms[i] = createProgram(GL_COMPUTE_SHADER, computeShaderFiles[i]); //From shaderMethods.hpp
		}
		scanUint = { computePrograms[7], computePrograms[8], computePrograms[9]};
		scanVec4 = { computePrograms[10], computePrograms[11], computePrograms[12]};
	}

	void init(const std::vector<Particle>& particles) {
		
		pnum = static_cast<int>(particles.size());
		BufferSize bsize = { static_cast<GLuint>(pnum), 0u };
		GLuint aabbWGnum = (static_cast<GLuint>(pnum) + AABBWorkgroupSize - 1) / AABBWorkgroupSize;
		
		aabbPartialNum = (pnum + AABBWorkgroupSize - 1) / AABBWorkgroupSize; //chaeck if need both
		
		// Main Buffers
		createBuffer(buffers.bufferSize, sizeof(GLuint) * 2, &bsize);
		createBuffer(buffers.particleBuffers[0], sizeof(Particle) * pnum, particles.data());
		createBuffer(buffers.particleBuffers[1], sizeof(Particle) * pnum);
		createBuffer(buffers.aabbBuffer, sizeof(GLuint) * 8);
		createBuffer(buffers.mortonBuffer[0], sizeof(Mcode) * pnum);
		createBuffer(buffers.mortonBuffer[1], sizeof(Mcode) * pnum);
		createBuffer(buffers.inodeBuffer, sizeof(Inode) * (pnum > 1 ? pnum - 1 : 0));
		createBuffer(buffers.octnodeBuffer, sizeof(Octnode) * calcOctBounds(pnum));
		createBuffer(buffers.scanDataBuffer, sizeof(glm::vec4) * pnum);
		createBuffer(buffers.momentBuffer, sizeof(glm::vec4) * pnum);
		createBuffer(buffers.momentBuffer, sizeof(glm::vec4) * pnum);
		
		createBuffer(buffers.scanScratchBuffer, sizeof(glm::vec4) * (SCAN_MAX_BLOCKS + 1u));

		// AABB scratch buffers
		createBuffer(buffers.aabbPartial, sizeof(GLuint) * 8 * aabbWGnum);
		
		// Radix scratch buffers
		createBuffer(buffers.radixHist, sizeof(GLuint) * 256 * aabbWGnum);
		createBuffer(buffers.radixTileOffsets, sizeof(GLuint) * 256 * aabbWGnum);
		createBuffer(buffers.radixTotals, sizeof(GLuint) * 256);
		createBuffer(buffers.radixBases, sizeof(GLuint) * 256);
		
		bindMainBuffers(buffers, pInput, mInput);

		// TODO: Calculate acc on each particle and store in particle.acc, use basic [slow] compute shader that runs once to initilize acc
		// Use that acc for velocity-verlet integration
	}

	// Returns the relevant buffer to the current step, modifies pbuff to sorted array.
	// If no step is specified, it will execute all steps and return the octnode buffer.
	GLuint build(GLuint* pbuff, int step = 7) {


		buildAABB();	//Tested and working
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
		if (step == 0) return buffers.aabbBuffer;

		buildMorton(); 
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
		if (step == 1) return buffers.mortonBuffer[mInput];

		sortMorton();
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
		if (step == 2) return buffers.mortonBuffer[mInput];

		mergeParticles();
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
		if (step == 3) return buffers.particleBuffers[pInput];

		buildRadix();
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
		if (step == 4) return buffers.inodeBuffer;
		
		calcOctOffsets();
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
		if (step == 5) return buffers.scanDataBuffer;

		buildOctree();
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
		if (step == 6) return buffers.octnodeBuffer;

		scanMoments();
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
		if (step == 7) return buffers.momentBuffer;

		

		return 0;
	}
private:
	
	void buildAABB() {

		if (pnum == 0) {
			std::cerr << "ERROR: Cannot build AABB with zero particles.\n";
			return;
		}

		//Calculate partial AABBs
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_AABB_PARTIAL, buffers.aabbPartial); // Bind the partial AABB buffer to the correct binding point
		glUseProgram(computePrograms[0]);
		glDispatchCompute(aabbPartialNum, 1, 1);
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT); // Ensure final AABB is visible to subsequent compute shaders.

		// Merge partial AABBs into final AABB
		GLuint countLocation = glGetUniformLocation(computePrograms[1], "aabbPartialNum");
		glUseProgram(computePrograms[1]);
		glUniform1ui(countLocation, aabbPartialNum);
		glDispatchCompute(1, 1, 1);
	}

	void buildMorton() {
		glUseProgram(computePrograms[2]);
		glDispatchCompute((pnum + workGroupSize - 1) / workGroupSize, 1, 1);		
	}

	void sortMorton() {
		constexpr GLuint TILE_SIZE = 256u;
		constexpr GLuint RADIX = 256u;
		constexpr GLuint RADIX_PASSES = 8u;

		const GLuint tileCount =
			(pnum + TILE_SIZE - 1u) / TILE_SIZE;

		if (tileCount > 4096u) throw std::runtime_error("Radix sort exceeds MAX_TILES");

		// Bind radix scratch buffers.
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_RADIX_HIST, buffers.radixHist);
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_RADIX_TILE_OFFSETS, buffers.radixTileOffsets);
		glBindBufferBase( GL_SHADER_STORAGE_BUFFER, SSBO_RADIX_TOTALS, buffers.radixTotals);
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_RADIX_BASES, buffers.radixBases);

		for (GLuint pass = 0; pass < RADIX_PASSES; ++pass)
		{
			// 1. Histogram
			glUseProgram(computePrograms[3]);
			glUniform1ui(glGetUniformLocation(computePrograms[3], "tileCount"), tileCount);
			glUniform1ui(glGetUniformLocation(computePrograms[3], "radixPass"), pass );
			
			glDispatchCompute(tileCount, 1, 1);
			glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

			// 2. Tile prefix
			glUseProgram(computePrograms[4]);
			glUniform1ui(glGetUniformLocation(computePrograms[4], "tileCount"), tileCount);
			glDispatchCompute(RADIX, 1, 1);
			glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

			// 3. Global digit prefix
			glUseProgram(computePrograms[5]);
			glDispatchCompute(1, 1, 1);
			glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

			// 4. Scatter ALL digits simultaneously
			glUseProgram(computePrograms[6]);
			glUniform1ui(glGetUniformLocation(computePrograms[6], "radixPass"), pass);
			glDispatchCompute(tileCount, 1, 1);
			glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

			// Swap Morton input/output.
			swapMortonBuffers();
		}
	}

	void mergeParticles() {
		if (pnum == 0) {
			std::cerr << "ERROR: Cannot build AABB with zero particles.\n";
			return;
		}

		UINT dispatchSize = (pnum + workGroupSize - 1u) / workGroupSize;

		//Calculate Predicates for each particle
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_SCAN_DATA, buffers.scanDataBuffer);
		glUseProgram(computePrograms[13]);
		glDispatchCompute(dispatchSize, 1, 1);
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT); // Ensure final predicates are visible to subsequent compute shaders.)

		//Scan Predicates to get new particle offsets
		exclusiveScanInPlace(buffers.scanDataBuffer, buffers.scanScratchBuffer, pnum, scanUint);
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

		//Merge Particles based on new offsets
		glUseProgram(computePrograms[14]);
		glDispatchCompute(dispatchSize, 1, 1);
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT); // Ensure final particles are visible to subsequent compute shaders.)

		//Update particle count
		glUseProgram(computePrograms[15]);
		glDispatchCompute(1, 1, 1);
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT); // Ensure final particle count is visible to subsequent compute shaders.)
		swapPointBuffers(); // Swap the input and output particle buffers for the next step
		swapMortonBuffers();
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT); // Ensure final particle count is visible to subsequent compute shaders.)
	}

	void buildRadix() {
		if (pnum < 2) return;
		const GLuint nodeCapacity = static_cast<GLuint>(pnum - 1);
		glUseProgram(computePrograms[16]);
		glDispatchCompute((nodeCapacity + workGroupSize - 1u) / workGroupSize, 1, 1);
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT); // Ensure Inodes are visible to subsequent compute shaders.)

	}

	void calcOctOffsets() {
		if (pnum < 2) return;
		const GLuint nodeCapacity = static_cast<GLuint>(pnum - 1);
		glUseProgram(computePrograms[17]);
		glDispatchCompute((nodeCapacity + workGroupSize - 1u) / workGroupSize, 1, 1);
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT); // Ensure Edge Counts are visible to subsequent compute shaders.)
		exclusiveScanInPlace(buffers.scanDataBuffer, buffers.scanScratchBuffer, nodeCapacity, scanUint);
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT); // Ensure Edge Counts are visible to subsequent compute shaders.)
	}

	void scanMoments() {
		std::cout << "NOT IMPLEMENTED: scanMoments()\n";
	}

	void buildOctree() {
		const GLuint workItems = pnum > 1 ? static_cast<GLuint>(pnum - 1) : 1u;
		glUseProgram(computePrograms[18]);
		glDispatchCompute((workItems + workGroupSize - 1u) / workGroupSize, 1, 1);
	}
	public:

	void exclusiveScanInPlace(GLuint dataBuffer, GLuint scratchBuffer, GLuint elementCount, const ScanPrograms& programs) {
		if (elementCount == 0u) return;

		const GLuint blockCount = (elementCount + SCAN_BLOCK_SIZE - 1u) / SCAN_BLOCK_SIZE;

		if (blockCount > SCAN_MAX_BLOCKS) {
			throw std::runtime_error("Exclusive scan exceeds MAX_BLOCKS");
		}

		// Bind the in-place data buffer and scratch buffer.
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_SCAN_DATA, dataBuffer);
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_SCAN_SCRATCH, scratchBuffer);

		// Stage 1: Local block scans
		glUseProgram(programs.blocks);
		glUniform1ui(glGetUniformLocation(programs.blocks, "elementCount"), elementCount);

		glDispatchCompute(blockCount, 1, 1);
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

		// Stage 2: Scan block totals
		glUseProgram(programs.blockSums);
		glUniform1ui(glGetUniformLocation(programs.blockSums, "blockCount"), blockCount);

		glDispatchCompute(1, 1, 1);

		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

		// Stage 3: Add global offsets
		glUseProgram(programs.addOffsets);
		glUniform1ui(glGetUniformLocation(programs.addOffsets, "elementCount"), elementCount);
		glDispatchCompute(blockCount, 1, 1);
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
	}

	private:

	// Swaps input and output particle buffers, ensuring that layout 0 is always the input particle buffer and layout 1 is always the output particle buffer
	void swapPointBuffers() {
		pInput ^= 1; // Toggle between 0 and 1

		// Ensure that layout 0 is always the input partilce buffer and layout 1 is always the output particle buffer
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_PARTICLE_INPUT, buffers.particleBuffers[pInput]);      
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_PARTICLE_OUTPUT, buffers.particleBuffers[1 - pInput]);
	}

	void swapMortonBuffers() {
		mInput ^= 1; // Toggle between 0 and 1

		// Ensure that layout 0 is always the input partilce buffer and layout 1 is always the output particle buffer
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_MORTON_INPUT, buffers.mortonBuffer[mInput]);
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_MORTON_OUTPUT, buffers.mortonBuffer[1 - mInput]);
	}

	// Calculactes the maximum number of octree nodes that can be created for a given number of particles and depth
	GLsizeiptr calcOctBounds(int particleCount) {
		// Maximum occupied cells per level, including depth-21 leaf nodes.
		UINT64 cellsAtDepth = 1;
		UINT64 total = 1;
		for (int depth = 1; depth <= 21; ++depth) {
			cellsAtDepth = std::min(cellsAtDepth * 8, static_cast<UINT64>(particleCount));
			total += cellsAtDepth;
		}
		return static_cast<GLsizeiptr>(total);
	}
};


//public:
//	void init(const std::vector<Particle>& particles);
//	GLuint build(GLuint &pbuff); // Returns obuff, modifies pbuff to sorted array.
//
//private:
//	void buildAABB();
//	void buildMorton();
//	void sortMorton();
//	void mergeParticles();
//	void buildRadix();
//	void calcInodeEdgeLengths();
//	void scanMoments();
//	void buildOctree();
//	void swapbuffers();
//
//
//
//	void OctBuilder::init(const std::vector<Particle>& particles) {
//		std::cout << "NOT IMPLEMENTED: init()\n";
//
//		std::vector<glm::vec4> colors(static_cast<std::size_t>(MaxParticles), glm::vec4(1.0f, 0.85f, 0.2f, 1.0f));
//		createBuffer(buffers.particleBuffers[0], sizeof(Particle) * particles.size(), particles.data());
//		createBuffer(buffers.particleBuffers[1], sizeof(Particle) * particles.size(), particles.data());
//		createBuffer(buffers.mortonBuffer, sizeof(Mcode) * MaxParticles);
//		createBuffer(buffers.inodeBuffer, sizeof(Inode) * MaxParticles);
//		createBuffer(buffers.octnodeBuffer, sizeof(Octnode) * (2 * MaxParticles));
//		createBuffer(buffers.accelerationBuffer, sizeof(glm::vec4) * MaxParticles);
//		createBuffer(buffers.colorBuffer, sizeof(glm::vec4) * colors.size(), colors.data());
//		createBuffer(buffers.aabbBuffer, sizeof(GLuint) * 8);
//		createBuffer(buffers.momentBuffer, sizeof(glm::vec4) * MaxParticles);
//		createBuffer(buffers.scanBuffer, sizeof(GLuint) * MaxParticles);
//
//		glGenVertexArrays(1, &vertexArray);
//		particleInput = 0;
//		bindStorageBuffers(buffers, particleInput);
//
//
//		// Initialize any necessary data structures or buffers here
//	}

