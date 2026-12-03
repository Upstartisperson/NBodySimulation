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
		
		// TODO: Goal Interactive N-Body Simulation with OpenGL and Compute Shaders 1M+ particles 
		 
		// Part 1: Octree Construction
		// Step 1-x: use method adapted from "Karras / Maximizing Parallelism in the Construction of BVHs, Octrees, and k-d Trees"
		// Step one: use compute shader to determine one AABB for the particles in pbuffI, [use parallel reduction to find min and max of each axis] Minimum AAB: [1,1,1] to prevent divbyzero
		// Step two: use compute shader to build Mcode buffer (mcodes); assign paricles a morton code based on their position (21 bit per axis representation scaled to AABB - To give maximum resolution)
		// Step three: use compute shader to sort mcodes based on their morton code (using radix sort [examine adapdive merge sort as an alternitve for nearly sorted arrays])
		// Step four: use compute shader to merge mcodes and particles (pbuffI) with the same morton code (itterate through mcode[parallel compaction]
				// Sum masses; Use COE; Perfectly inelastic collision; 
				// Each particle has an E value use this to conserve energy
				// Merge into the mcode and partilce with the smallest id; set mass of other particle = -1]
				// Construct sorted (and merged) particle buffer [name pbuffO] (sorted by mcode) 
		// Step five: use compute shader to construct binary radix-tree (consturct internal nodes) [store parent index for each internal node; store δ (prefix length)] 
		// Step six: use compute shader to calculate [octOffset] with exclusive parallel-prefix sum [scan] of the internal nodes edge length [⌊δ_LeftChild / 3⌋ − ⌊δ / 3⌋ + ⌊δ_RightChild / 3⌋ − ⌊δ / 3⌋]] 
		// Step seven: use compute shader to scan pbuffO (sorted by mcodes) for particle mass, and first moment of mass (M1) vec4 (M1x, M1y, M1z, m)
		// Step eight use compute shader to construct octree
			// Run once for every internal node (i) then look to Inode children
				// In the case inode[0].δ !=0, [ex. all particles alined in x], children of inode[0] do not connect directly to octree root
					// Must calculate root offset: rootOffset = (inode[0].δ !=0) ? inode[0].δ / 3 : 0;
					// Generate root edge
				// Left child offset = octOffset[i] + rootOffset + 1
					// Generate octnode edges, finding # of octnodes generated (lCount), itterate through oct-indexs spanned by Lchild, connecting nodes along the way
					// Store mRange of generated octnode = mRange of Lchild
					// Connect root of oct-chain: Walk up parent radix node find first edge that generated an octnode, connect to that octnode. 
					// If no parent generated an octnode, connect to root of octree (at rootOffset)
				// Right child offset = octOffset[i] + lCounts[i] + rootOffset + 1
					// Generate octnode edges, finding # of octnodes generated (rCount), itterate through oct-indexs spanned by rChild, connecting nodes along the way
					// Store mRange of generated octnode = mRange of Rchild
					// Connect root of oct-chain. Walk up parent radix node find first edge that generated an octnode, connect to that octnode. 
					// If no parent generated an octnode, connect to root of octree (at rootOffset)
		// Step nine: use compute shader to calculate center of mass and total mass for each octnode (using mRange and exclusivly scanned M1, m buffers)
		// Step ten: swap pbuffO and pbuffI (pbuffI = pbuffO; pbuffO = pbuffI) pubffI will be used by next iteration

		// Part 2 (electric boogaloo): Simulate particle interactions and update particle positions and velocities
		// Step one: Use compute shader to compute gravity acceleration with Barnes-Hut algorithm using octree and center of mass for each octnode (using mRange to find the range of particles in pbuffO)
			// Additionally allow user to provide a strong gravitiaional force with thier mouse pulling, (and pushing) particles away
			// Store acceleration in new buffer [name: pAccBuff type: vec3] (using particle id to index into pAccBuff)	
		// Step two: Update particle positions and velocities using velocity-verlet integration method (using pbuffI)
			// In pbuffI: update posistion, velocity, and acceleration from pAccBuff
		
		// Part 3: Render particles
		// Step one: use compute shader to update particle colors based on their energy and mass 
			// mass and energy will be used to sample a 2d texture giving a color and intensity (rgb not clamped) based on mass and energy (mass = x axis, energy = y axis) (log scale for both axes)
			// texture also stores the rate of decay of the particle energy until it reaches 0 (equalibrium).
			// Compute shader will update the particle energy based on the decay rate and the time step (dt) of the simulation. The energy will be used to modulate the particle's emissivity, resulting in a flash of light after a collision. The energy will also be used to determine the color of the particle, with higher energy particles appearing brighter and more colorful. The mass of the particle will also affect its color, with heavier particles appearing darker and less colorful. The final color of the particle will be a combination of its mass and energy, resulting in a dynamic and visually interesting simulation.
			// Internal energy only serves to augment a particle's emissivity for a short time after a collision, it does not affect the particle's mass or velocity.
			// compute shader stores calculate values in companion buffer [name: pColBuff type: vec4 (r, g, b, a)]
		// Step two: use pbuffI as vertex input to render particles as points in 3D space (using glDrawArrays(GL_POINTS, 0, numParticles)) //numParticles = number of active particles
		// Step three: use frag shader to sample pColBuff for each particle and output the color to the framebuffer (using vertexid to index into pColBuff), use unclamped HDR colors
		// Step four: use frag shader to apply bloom effect to the framebuffer (using a gaussian blur kernel) to simulate light scattering and glow around the particles, use unclamped HDR colors
		// Step five: use frag shader to apply tone mapping to the framebuffer (using a filmic tone mapping curve) to convert the unclamped HDR colors to LDR colors for display on the screen, use unclamped HDR colors
		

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
