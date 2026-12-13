#pragma once
#include <vector>
#include <array>

#include "utils.h"

//#include "generateParticles.cpp"
#include "ShaderMethods.hpp"
#include "shaders/Common/SSBOBindings.h"

class OctBuilder
{
private: 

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
	GLuint octnodeCapacity = 1;
	GLint octreeLinkPassLocation = -1;

public:
	StorageBuffers buffers;
	ScanPrograms scanUint;
	ScanPrograms scanVec4;
	
	OctBuilder() {
		for (std::size_t i = 0; i < ComputeShaderCount; ++i) {
			computePrograms[i] = createProgram(GL_COMPUTE_SHADER, computeShaderFiles[i]); //From shaderMethods.hpp
		}
		octreeLinkPassLocation = glGetUniformLocation(computePrograms[18], "linkPass");
		scanUint = { computePrograms[7], computePrograms[8], computePrograms[9]};
		scanVec4 = { computePrograms[10], computePrograms[11], computePrograms[12]};
	}

	StorageBuffers* init(const std::vector<Particle>& particles) {
		
		pnum = static_cast<int>(particles.size());
		SimInfo sinfo = { { glm::vec4(0.0), glm::vec4(0.0) }, static_cast<GLuint>(pnum), 0u };
		GLuint aabbWGnum = (static_cast<GLuint>(pnum) + WORK_GROUP_SIZE - 1) / WORK_GROUP_SIZE;
		
		aabbPartialNum = (pnum + WORK_GROUP_SIZE - 1) / WORK_GROUP_SIZE; //chaeck if need both
		octnodeCapacity = pnum > 0 ? 2u * static_cast<GLuint>(pnum) - 1u : 1u;
		const GLuint childCapacity = octnodeCapacity > 1u ? octnodeCapacity - 1u : 1u;

		// Main Buffers
		createBuffer(buffers.bufferSize, sizeof(SimInfo), &sinfo);
		createBuffer(buffers.particleBuffers[0], sizeof(Particle) * pnum, particles.data());
		createBuffer(buffers.particleBuffers[1], sizeof(Particle) * pnum);
		createBuffer(buffers.mortonBuffer[0], sizeof(Mcode) * pnum);
		createBuffer(buffers.mortonBuffer[1], sizeof(Mcode) * pnum);
		createBuffer(buffers.inodeBuffer, sizeof(Inode) * (pnum > 1 ? pnum - 1 : 0));
		
		createBuffer(buffers.octnodeBuffer, sizeof(Octnode) * octnodeCapacity);
		createBuffer(buffers.octChildBuffer, sizeof(GLuint) * childCapacity);
		createBuffer(buffers.octChildOffsetBuffer, sizeof(GLuint) * octnodeCapacity);
		createBuffer(buffers.scanDataBuffer, sizeof(glm::vec4) * (pnum + 1));
		//createBuffer(buffers.momentBuffer, sizeof(glm::vec4) * (pnum + 1));
		
		
		//createBuffer(buffers.accelerationBuffer, sizeof(glm::vec4) * std::max(1, pnum)); // 
		
		createBuffer(buffers.scanScratchBuffer, sizeof(glm::vec4) * (SCAN_MAX_BLOCKS + 1u));

		// AABB scratch buffers
		createBuffer(buffers.aabbPartial, sizeof(GLuint) * 8 * aabbWGnum);
		
		// Radix scratch buffers
		createBuffer(buffers.radixHist, sizeof(GLuint) * 256 * aabbWGnum);
		createBuffer(buffers.radixTileOffsets, sizeof(GLuint) * 256 * aabbWGnum);
		createBuffer(buffers.radixTotals, sizeof(GLuint) * 256);
		createBuffer(buffers.radixBases, sizeof(GLuint) * 256);
		
		bindMainBuffers(buffers, pInput, mInput);

		return &buffers;

		// TODO: Calculate acc on each particle and store in particle.acc, use basic [slow] compute shader that runs once to initilize acc
		// Use that acc for velocity-verlet integration
	}

	// Returns the relevant buffer to the current step, modifies pbuff to sorted array.
	// Step 7 returns the moments prefix buffer, and step 8 returns the acceleration buffer.
	GLuint build(int step = -1) {

		buildAABB();	//Tested and working
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
		if (step == 0) return buffers.bufferSize;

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
		if (step == 8) return calculateGravity();

		return 0;
	}
	// Computes acceleration from the current tree and its completed moments.
	GLuint calculateGravity(float theta = 0.5f, float gravityConstant = 1.0f, float softeningSquared = 0.0001f) {
		if (pnum == 0) return buffers.scanDataBuffer;

		const GLuint program = computePrograms[21];
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_ACCELERATION, buffers.scanDataBuffer);
		glUseProgram(program);
		glUniform1f(glGetUniformLocation(program, "theta"), theta);
		glUniform1f(glGetUniformLocation(program, "gravityConstant"), gravityConstant);
		glUniform1f(glGetUniformLocation(program, "softeningSquared"), softeningSquared);
		glDispatchCompute((static_cast<GLuint>(pnum) + WORK_GROUP_SIZE - 1u) / WORK_GROUP_SIZE, 1, 1);
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
		return buffers.scanDataBuffer;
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
		glDispatchCompute((pnum + WORK_GROUP_SIZE - 1) / WORK_GROUP_SIZE, 1, 1);		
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

		UINT dispatchSize = (pnum + WORK_GROUP_SIZE - 1u) / WORK_GROUP_SIZE;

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
		glDispatchCompute((nodeCapacity + WORK_GROUP_SIZE - 1u) / WORK_GROUP_SIZE, 1, 1);
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT); // Ensure Inodes are visible to subsequent compute shaders.)

	}

	void calcOctOffsets() {
		if (pnum < 2) return;
		const GLuint nodeCapacity = static_cast<GLuint>(pnum - 1);
		glUseProgram(computePrograms[17]);
		glDispatchCompute((nodeCapacity + WORK_GROUP_SIZE - 1u) / WORK_GROUP_SIZE, 1, 1);
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT); // Ensure Edge Counts are visible to subsequent compute shaders.)
		exclusiveScanInPlace(buffers.scanDataBuffer, buffers.scanScratchBuffer, nodeCapacity, scanUint);
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT); // Ensure Edge Counts are visible to subsequent compute shaders.)
	}

	void scanMoments() {
		if (pnum == 0) return;

		const GLuint prefixCount = static_cast<GLuint>(pnum) + 1u;
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_SCAN_DATA, buffers.momentBuffer);
		glUseProgram(computePrograms[19]);
		glDispatchCompute((prefixCount + WORK_GROUP_SIZE - 1u) / WORK_GROUP_SIZE, 1, 1);
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

		exclusiveScanInPlace(buffers.momentBuffer, buffers.scanScratchBuffer, prefixCount, scanVec4);
		glUseProgram(computePrograms[20]);
		glDispatchCompute((octnodeCapacity + WORK_GROUP_SIZE - 1u) / WORK_GROUP_SIZE, 1, 1);
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_SCAN_DATA, buffers.scanDataBuffer);
	}

	void buildOctree() {
		const GLuint workItems = pnum > 1 ? static_cast<GLuint>(pnum - 1) : 1u;
		const GLuint groups = (workItems + WORK_GROUP_SIZE - 1u) / WORK_GROUP_SIZE;
		// The scan covers capacity, so unused entries must contribute zero.
		glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
		glClearNamedBufferData(buffers.octChildOffsetBuffer, GL_R32UI, GL_RED_INTEGER, GL_UNSIGNED_INT, nullptr);
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_OCT_CHILD_OFFSETS, buffers.octChildOffsetBuffer);
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_OCT_CHILDREN, buffers.octChildBuffer);
		glUseProgram(computePrograms[18]);
		glUniform1i(octreeLinkPassLocation, GL_FALSE);
		glDispatchCompute(groups, 1, 1);
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

		exclusiveScanInPlace(buffers.octChildOffsetBuffer, buffers.scanScratchBuffer, octnodeCapacity, scanUint);
		glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_SCAN_DATA, buffers.scanDataBuffer);
		glUseProgram(computePrograms[18]);
		glUniform1i(octreeLinkPassLocation, GL_TRUE);
		glDispatchCompute(groups, 1, 1);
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

};

