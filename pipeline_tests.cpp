#include "pipeline_tests.h"

#include <iostream>

#include "gl_core_4_3.h"

bool PipelineTests::run(const std::vector<Stage>& stages) {
	bool passed = true;

	while (glGetError() != GL_NO_ERROR) {
	}

	for (const Stage& stage : stages) {
		try {
			stage.second();
			const GLenum error = glGetError();
			if (error != GL_NO_ERROR) {
				std::cerr << "[FAIL] " << stage.first
						  << " produced OpenGL error 0x" << std::hex << error
						  << std::dec << '\n';
				passed = false;
			} else {
				std::cout << "[PASS] " << stage.first << '\n';
			}
		} catch (const std::exception& exception) {
			std::cerr << "[FAIL] " << stage.first << ": "
					  << exception.what() << '\n';
			passed = false;
		}
	}

	return passed;
}
