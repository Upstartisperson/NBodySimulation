#pragma once
#include <vector>
#include <array>

#include "utils.h"
#include "OctBuilder.c"
#include "ShaderMethods.hpp"

class Simulation {
public : 
	OctBuilder builder;
	const static int simShaderCount = 4;
	std::string simShaderFiles[simShaderCount] = {
		"shaders/Simulation/allPairsGravity.comp",
		"shaders/Simulation/barnesHutGravity.comp",
		"shaders/Simulation/updateAcceleration.comp",
		"shaders/Simulation/velocityVerlet.comp",
	};
	GLuint simPrograms[simShaderCount];
	const StorageBuffers* buffers;
	const int pnum;
	const float theta;
	const float gravityConstant;
	const float softeningSquared;
	const float dt;

	Simulation() = delete;

	Simulation(int pnum, float theta, float gravityConstant, float softeningSquared, float dt)
		: builder(), buffers(&builder.buffers), pnum(pnum), theta(theta), gravityConstant(gravityConstant), softeningSquared(softeningSquared), dt(dt) {
		for (int i = 0; i < simShaderCount; i++) {
			simPrograms[i] = createProgram(GL_COMPUTE_SHADER, simShaderFiles[i]);
		}
		glUseProgram(simPrograms[0]);
		glUniform1f(glGetUniformLocation(simPrograms[0], "gravityConstant"), gravityConstant);
		glUniform1f(glGetUniformLocation(simPrograms[0], "softeningSquared"), softeningSquared);
		glUseProgram(simPrograms[1]);
		glUniform1f(glGetUniformLocation(simPrograms[1], "theta"), theta);
		glUniform1f(glGetUniformLocation(simPrograms[1], "gravityConstant"), gravityConstant);
		glUniform1f(glGetUniformLocation(simPrograms[1], "softeningSquared"), softeningSquared);
		glUseProgram(simPrograms[3]);
		glUniform1f(glGetUniformLocation(simPrograms[3], "dt"), dt);
	}

	void init(std::vector<Particle>& particles) {
		// Implementation for initializing particles
		builder.init(particles);
		builder.build(); //Build the octree and related structures
		calculateGravityBarnesHut(); //Calculate the initial accelerations using Barnes-Hut
		updateAcceleration(); //Update the acceleration buffer with the calculated accelerations
	}

	void stepSim() {
		builder.build(); //Build the octree and related structures
		calculateGravityBarnesHut(); //Calculate the accelerations using Barnes-Hut
		updatePositions();
		//updateAcceleration(); //Update the acceleration buffer with the calculated accelerations
	}

	void stepAllpairs() {
		caclGravityAllPairs(); //Calculate the accelerations using all-pairs
		updatePositions();
		//updateAcceleration(); //Update the acceleration buffer with the calculated accelerations
	}

	void cleanup() {
		for (GLuint& program : simPrograms)
			if (program) glDeleteProgram(program);
		
	}



	void updatePositions() {
		glUseProgram(simPrograms[3]);
		glDispatchCompute((static_cast<GLuint>(pnum) + WORK_GROUP_SIZE - 1u) / WORK_GROUP_SIZE, 1, 1);
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
	}

	void updateAcceleration() {
		glUseProgram(simPrograms[2]);
		glDispatchCompute((static_cast<GLuint>(pnum) + WORK_GROUP_SIZE - 1u) / WORK_GROUP_SIZE, 1, 1);
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
	}

	void calculateGravityBarnesHut() {
		if (pnum == 0) return;

		glUseProgram(simPrograms[1]);
		glUniform1f(glGetUniformLocation(simPrograms[1], "theta"), theta);
		glUniform1f(glGetUniformLocation(simPrograms[1], "gravityConstant"), gravityConstant);
		glUniform1f(glGetUniformLocation(simPrograms[1], "softeningSquared"), softeningSquared);
		glDispatchCompute((static_cast<GLuint>(pnum) + WORK_GROUP_SIZE - 1u) / WORK_GROUP_SIZE, 1, 1);
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
	}

	void caclGravityAllPairs(float theta = 0.5f, float gravityConstant = 1.0f, float softeningSquared = 0.0001f) {
		if (pnum == 0) return;

		glUseProgram(simPrograms[0]);
		glDispatchCompute((static_cast<GLuint>(pnum) + WORK_GROUP_SIZE - 1u) / WORK_GROUP_SIZE, 1, 1);
		glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
	}

};