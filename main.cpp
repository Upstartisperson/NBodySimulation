#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <array>
#include <iostream>
#include <stdexcept>
#include "utils.h"

#include "gl_core_3_3.h"
#define GLFW_INCLUDE_NONE
#include <GLFW/glfw3.h>
 
namespace {
GLFWwindow* window = nullptr;
GLuint shaderProgram = 0;
GLuint vertexArray = 0;
GLuint vertexBuffer = 0;

void errorCallback(int error, const char* description) {
	std::cerr << "GLFW error " << error << ": "
			  << (description ? description : "Unknown error") << '\n';
}

void keyCallback(GLFWwindow* window, int key, int, int action, int) {
	if (key == GLFW_KEY_ESCAPE && action == GLFW_PRESS)
		glfwSetWindowShouldClose(window, GLFW_TRUE);
}

void framebufferSizeCallback(GLFWwindow*, int width, int height) {
	glViewport(0, 0, width, height);
}

void createPointPipeline() {
	const GLuint vertexShader = compileShader(GL_VERTEX_SHADER, "shaders/points.vert");
	const GLuint fragmentShader = compileShader(GL_FRAGMENT_SHADER, "shaders/points.frag");
	std::vector<GLuint> shaders = { vertexShader, fragmentShader };
	shaderProgram = linkProgram(shaders);

	for (auto s : shaders)
		glDeleteShader(s);
	shaders.clear();

	const std::array<float, 10> vertices = {
		-0.8f, -0.5f,
		-0.4f,  0.5f,
		 0.0f, -0.2f,
		 0.4f,  0.6f,
		 0.8f, -0.4f
	};

	glGenVertexArrays(1, &vertexArray);
	glGenBuffers(1, &vertexBuffer);
	glBindVertexArray(vertexArray);
	glBindBuffer(GL_ARRAY_BUFFER, vertexBuffer);
	glBufferData(GL_ARRAY_BUFFER, sizeof(vertices), vertices.data(), GL_STATIC_DRAW);
	glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), nullptr);
	glEnableVertexAttribArray(0);
	glBindVertexArray(0);
}

void cleanup() {
	if (shaderProgram) glDeleteProgram(shaderProgram);
	if (vertexBuffer) glDeleteBuffers(1, &vertexBuffer);
	if (vertexArray) glDeleteVertexArrays(1, &vertexArray);
	if (window) {
		glfwDestroyWindow(window);
		window = nullptr;
	}
	glfwTerminate();
}
}

int main() {

	

	#pragma region Window Setup



	glfwSetErrorCallback(errorCallback);

	if (!glfwInit()) {
		std::cerr << "Could not initialize GLFW.\n";
		return 1;
	}

	glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
	glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
	glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#ifdef __APPLE__
	glfwWindowHint(GLFW_OPENGL_FORWARD_COMPAT, GLFW_TRUE);
#endif

	window = glfwCreateWindow(800, 600, "GLFW Window", nullptr, nullptr);
	if (!window) {
		std::cerr << "Could not create the GLFW window.\n";
		cleanup();
		return 1;
	}

	glfwMakeContextCurrent(window);
	glfwSwapInterval(1);
	glfwSetKeyCallback(window, keyCallback);
	glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);

	int width = 0;
	int height = 0;
	glfwGetFramebufferSize(window, &width, &height);
	glViewport(0, 0, width, height);
	glClearColor(0.0, 0.0f, 0.0f, 0.0f);

	std::cout << "GLFW " << glfwGetVersionString() << '\n'
			  << "OpenGL " << glGetString(GL_VERSION) << '\n';

	std::cout << "GPU: "
		<< glGetString(GL_RENDERER) << '\n';

	std::cout << "OpenGL: "
		<< glGetString(GL_VERSION) << '\n';

	std::cout << "Vendor: "
		<< glGetString(GL_VENDOR) << '\n';
#pragma endregion

	createPointPipeline();



	// Main loop
	while (!glfwWindowShouldClose(window)) {
		
		// TODO:: Goal Interactive N-Body Simulation with OpenGL and Compute Shaders 1M+ particles
		// Step 1-4: use method adapted from "Karras / Maximizing Parallelism in the Construction of BVHs, Octrees, and k-d Trees"
		// Step one: use compute shader to determine a AABB for the particles
		// Step two: use compute shader to assing paricles a morton code based on their position (scaled to AABB - To give maximum resolution)
		// Step three: use compute shader to sort the particles based on their morton code (using radix sort)
		// Step four: use compute shader to merge particles with the same morton code into a single particle [parrell compaction]
				// [sum masses; use COE; perfecltly inelastic collision; Each particle has an E value use this to conserve energy; merge into the particle with the smallest id; set mass of other particle = -1]
		// Step five: use compute shader to construct binary radix-tree (consturct internal nodes) [store parent index for each internal node / store ⌊δc / 3⌋ − ⌊δp / 3⌋ ] 
		// Step six: use compute shader to calculate parrell-prefix sum of the internal nodes to determine the index of each node in the final octree


		// Display results
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
		glUseProgram(shaderProgram);
		glBindVertexArray(vertexArray);
		glPointSize(2.0f);
		glDrawArrays(GL_POINTS, 0, 5);
		glfwSwapBuffers(window);
		glfwPollEvents();
	}

	cleanup();
	return 0;
}
