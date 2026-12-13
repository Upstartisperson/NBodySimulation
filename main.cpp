#ifndef NOMINMAX
#define NOMINMAX
#endif

#include <algorithm>
#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <bit>
#include <chrono>



#include "ShaderMethods.hpp"
#include "pipeline_tests.h"
#include "utils.h"
#include "Simulation.cpp"
#include "ParticleRenderer.hpp"
#include "GenerateParticles.cpp"

class Timer {
public:
    Timer() { reset(); }

    void reset() {
        m_start = std::chrono::steady_clock::now();
    }

    // Returns elapsed time in seconds as a float
    float elapsedSeconds() const {
        auto now = std::chrono::steady_clock::now();
        return std::chrono::duration<float>(now - m_start).count();
    }

    // Returns elapsed time in milliseconds
    long long elapsedMilliseconds() const {
        auto now = std::chrono::steady_clock::now();
        return std::chrono::duration_cast<std::chrono::milliseconds>(now - m_start).count();
    }

private:
    std::chrono::steady_clock::time_point m_start;
};


namespace {

GLFWwindow* window = nullptr;

void cleanup() {
    if (window) glfwDestroyWindow(window);
    glfwTerminate();
}

}

int main() {
    try {
#pragma region WINDOWSETUP
        glfwSetErrorCallback(errorCallback);
        if (!glfwInit()) throw std::runtime_error("Could not initialize GLFW.");

        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        window = glfwCreateWindow(1000, 800, "GPU N-Body Simulation", nullptr, nullptr);
        if (!window) throw std::runtime_error("Could not create an OpenGL 4.6 window.");
        glfwMakeContextCurrent(window);
        glfwSwapInterval(1);
        glfwSetKeyCallback(window, keyCallback);
#pragma endregion
        int pnum = 1.2e6; // 5e5
		int gnum = 5; //15
        int gmass = 1e8;
		float prange = 7e5;
		float grange = 1e6;
        float gconst = 1e0;

        std::cout << "number of Partilces: " << pnum << "\n";


        //std::vector<Particle> particles = GenerateParticles(42).genGalaxy(gnum, pnum, gmass, grange, prange, gconst);
        std::vector<Particle> particles = GenerateParticles(42).genGalaxyCluster(gnum, pnum, gmass, grange, prange, gconst);

        //std::vector<Particle> particles(static_cast<std::size_t>(5));
        //particles[0] = {{-0.8f, -0.5f, 0.0f}, 100.0f, {}, 0.0f, {}, 0.0f};
        //particles[1] = {{-0.4f,  0.5f, 0.0f}, 1.0f, {}, 0.0f, {}, 1.0f};
        //particles[2] = {{ 0.0f, -0.2f, 0.0f}, 1.0f, {}, 0.0f, {}, 2.0f};
        //particles[3] = {{ 0.4f,  0.6f, 0.0f}, 1.0f, {}, 0.0f, {}, 3.0f};
        //particles[4] = {{ 0.8f, -0.4f, 0.0f}, 1.0f, {}, 0.0f, {}, 4.0f};

		Simulation sim = Simulation(
            static_cast<int>(particles.size()),  //pnum
			3.0f,                                //theta
			gconst,                                //gravityConstant
			1e0,                                //softeningSquared
			10);                              //timeStep
        sim.init(particles);
        
        

        GLint maxBindings = 0;
        GLint maxComputeBlocks = 0;

        glGetIntegerv(GL_MAX_SHADER_STORAGE_BUFFER_BINDINGS, &maxBindings);
        glGetIntegerv(GL_MAX_COMPUTE_SHADER_STORAGE_BLOCKS, &maxComputeBlocks);

        std::cout << "Maximum SSBO bindings: " << maxBindings << '\n';
        std::cout << "Maximum compute SSBO blocks: " << maxComputeBlocks << '\n';

        if (maxComputeBlocks < 11) {
            std::cout << "Not Enough Buffer Binding Slots Exposed (<11)\n";
            cleanup();
            return 0;
        }

        ParticleRenderer renderer(window, sim.builder.buffers.bufferSize);
        sim.stepSim();
		Timer  renderTimer;
		renderTimer.reset();
#pragma region MAIN_LOOP
        while (!glfwWindowShouldClose(window)) {
            sim.stepSim();
            //sim.stepAllpairs();
            renderer.draw();
            glfwSwapBuffers(window);
            glfwPollEvents();
            float fps = 1000.0f / static_cast<float>(renderTimer.elapsedMilliseconds());
			std::cout << "FPS: " << fps << "\n";
			renderTimer.reset();
        }
#pragma endregion
    } catch (const std::exception& exception) {
        std::cerr << "Fatal error: " << exception.what() << '\n';
        cleanup();
        return 1;
    }

    cleanup();
    return 0;

}
