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



	StorageBuffers buffers;
	GLuint vertexArray = 0;
	GLuint pInput = 0; // Index of the current input particle buffer (0 or 1)
	GLuint mInput = 0; // Index of the current input morton buffer (0 or 1)
	
	GLuint computePrograms[ComputeShaderCount] = {};

	int pnum = 0;
	int aabbPartialNum = 0;

public:

	OctBuilder() {
		for (std::size_t i = 0; i < ComputeShaderCount; ++i) {
			computePrograms[i] = createProgram(GL_COMPUTE_SHADER, computeShaderFiles[i]); //From shaderMethods.hpp
		}
	}

	void init(const std::vector<Particle>& particles) {
		
		pnum = static_cast<int>(particles.size());
		GLuint aabbWGnum = (static_cast<GLuint>(pnum) + AABBWorkgroupSize - 1) / AABBWorkgroupSize;
		
		aabbPartialNum = (pnum + AABBWorkgroupSize - 1) / AABBWorkgroupSize; //chaeck if need both
		
		// Main Buffers
		createBuffer(buffers.particleNumber, sizeof(GLuint), &pnum);
		createBuffer(buffers.particleBuffers[0], sizeof(Particle) * pnum, particles.data());
		createBuffer(buffers.particleBuffers[1], sizeof(Particle) * pnum);
		createBuffer(buffers.aabbBuffer, sizeof(GLuint) * 8);
		createBuffer(buffers.mortonBuffer[0], sizeof(Mcode) * pnum);
		createBuffer(buffers.mortonBuffer[1], sizeof(Mcode) * pnum);
		createBuffer(buffers.inodeBuffer, sizeof(Inode) * (pnum - 1));
		createBuffer(buffers.octnodeBuffer, sizeof(Octnode) * calcOctBounds(pnum));
		createBuffer(buffers.scanBuffer, sizeof(GLuint) * pnum);
		createBuffer(buffers.momentBuffer, sizeof(glm::vec4) * pnum);
		createBuffer(buffers.momentBuffer, sizeof(glm::vec4) * pnum);

		// AABB scratch buffers
		createBuffer(buffers.aabbPartial, sizeof(GLuint) * 8 * aabbWGnum);
		
		// Radix scratch buffers
		createBuffer(buffers.radixHist, sizeof(GLuint) * 256 * aabbWGnum);
		createBuffer(buffers.radixTileOffsets, sizeof(GLuint) * 256 * aabbWGnum);
		createBuffer(buffers.radixTotals, sizeof(GLuint) * 256);
		createBuffer(buffers.radixBases, sizeof(GLuint) * 256);



		//createBuffer(buffers.accelerationBuffer, sizeof(glm::vec4) * pnum);
		//createBuffer(buffers.colorBuffer, sizeof(glm::vec4) * pnum);


		

		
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

		scanOffsets();
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
		if (step == 5) return buffers.scanBuffer;

		scanMoments();
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
		if (step == 6) return buffers.momentBuffer;

		buildOctree();
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
		if (step == 7) return buffers.octnodeBuffer;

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

		const GLuint tileCount = (pnum + 1023u) / 1024u;

		for (GLuint pass = 0; pass < 8; ++pass)
		{
			// Bind scratch buffers for radix sort
			glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_RADIX_HIST, buffers.radixHist);
			glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_RADIX_TILE_OFFSETS, buffers.radixTileOffsets);
			glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_RADIX_TOTALS, buffers.radixTotals);
			glBindBufferBase(GL_SHADER_STORAGE_BUFFER, SSBO_RADIX_BASES, buffers.radixBases);

			// 1. Calculate tile histograms		
			glUseProgram(computePrograms[3]);
			glUniform1ui(glGetUniformLocation(computePrograms[3], "tileCount"), tileCount);
			glUniform1ui(glGetUniformLocation(computePrograms[3], "radixPass"), pass);

			glDispatchCompute(tileCount, 1, 1);
			glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

			// 2. Calculate exclusive tile offsets.
			glUseProgram(computePrograms[4]);
			glUniform1ui(glGetUniformLocation(computePrograms[4], "tileCount"), tileCount);

			glDispatchCompute(256, 1, 1);
			glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
			
			// 3. Calculate global digit bases.
			glUseProgram(computePrograms[5]);

			glDispatchCompute(1, 1, 1);
			glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

			// 4. Stable scatter, one digit at a time.
			glUseProgram(computePrograms[6]);

			glUniform1ui(glGetUniformLocation(computePrograms[6], "radixPass"), pass);

			for (GLuint digit = 0; digit < 256; ++digit)
			{
				glUniform1ui(
					glGetUniformLocation(computePrograms[6], "targetDigit"),
					digit
				);

				glDispatchCompute(tileCount, 1, 1);
				glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
			}
			
			swapMortonBuffers();
		}
	}

	void mergeParticles() {
		std::cout << "NOT IMPLEMENTED: mergeParticles()\n";
	}

	void buildRadix() {
		std::cout << "NOT IMPLEMENTED: buildRadix()\n";
	}

	void scanOffsets() {
		std::cout << "NOT IMPLEMENTED: scanOffsets()\n";
	}

	void scanMoments() {
		std::cout << "NOT IMPLEMENTED: scanMoments()\n";
	}

	void buildOctree() {
		std::cout << "NOT IMPLEMENTED: buildOctree()\n";
	}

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
	int calcOctBounds(int pnum, int depth = 21) {
		int sum = 1;
		for (int i = 1; i < depth; i++)
		{
			int a = static_cast<int>(pow(8, i));
			sum += (a > pnum) ? pnum : a;
		}
		return sum;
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
//	void scanOffsets();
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

