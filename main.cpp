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


#include "ShaderMethods.hpp"
#include "pipeline_tests.h"
#include "utils.h"
#include "Simulation.cpp"

namespace {

constexpr GLuint WorkgroupSize = 256;
constexpr GLuint MaxParticles = 1024;
constexpr GLuint InitialParticleCount = 5;

GLFWwindow* window = nullptr;
StorageBuffers buffers;
GLuint pointProgram = 0;
GLuint computePrograms[ComputeShaderCount] = {};
GLuint vertexArray = 0;
GLuint particleInput = 0;
GLuint activeParticles = InitialParticleCount;


void dispatch(GLuint program, GLuint itemCount = MaxParticles) {
    glUseProgram(program);
    bindMainBuffers(buffers, particleInput, 0);
    glDispatchCompute(std::max(1u, (itemCount + WorkgroupSize - 1) / WorkgroupSize), 1, 1);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_VERTEX_ATTRIB_ARRAY_BARRIER_BIT);
}

void renderParticles() {
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glUseProgram(pointProgram);
    glBindVertexArray(vertexArray);
    glEnable(GL_PROGRAM_POINT_SIZE);

    bindMainBuffers(buffers, particleInput, 0);
    
    glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(activeParticles));
    //glDrawArrays(GL_POINTS, 0, 5);
}

void stepApplyBloom() { dispatch(computePrograms[12]); }
void stepApplyToneMapping() { dispatch(computePrograms[13]); }

void cleanup() {
    if (window) glfwMakeContextCurrent(window);
    if (pointProgram) glDeleteProgram(pointProgram);
    for (GLuint& program : computePrograms)
        if (program) glDeleteProgram(program);
    if (vertexArray) glDeleteVertexArrays(1, &vertexArray);
    if (buffers.particleBuffers[0]) glDeleteBuffers(2, buffers.particleBuffers);
    //if (buffers.mortonBuffer) glDeleteBuffers(1, &buffers.mortonBuffer);
    if (buffers.inodeBuffer) glDeleteBuffers(1, &buffers.inodeBuffer);
    if (buffers.octnodeBuffer) glDeleteBuffers(1, &buffers.octnodeBuffer);
    //if (buffers.accelerationBuffer) glDeleteBuffers(1, &buffers.accelerationBuffer);
    //if (buffers.colorBuffer) glDeleteBuffers(1, &buffers.colorBuffer);
    if (buffers.aabbBuffer) glDeleteBuffers(1, &buffers.aabbBuffer);
    if (buffers.momentBuffer) glDeleteBuffers(1, &buffers.momentBuffer);
    if (buffers.scanDataBuffer) glDeleteBuffers(1, &buffers.scanDataBuffer);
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
        glfwSetFramebufferSizeCallback(window, framebufferSizeCallback);
#pragma endregion
        
        pointProgram = createGraphicsProgram("shaders/Rendering/points.vert", "shaders/Rendering/points.frag");
        glGenVertexArrays(1, &vertexArray);

        std::vector<Particle> particles(static_cast<std::size_t>(5));
        particles[0] = {{-0.8f, -0.5f, 0.0f}, 1.0f, {}, 0.0f, {}, 0.0f};
        particles[1] = {{-0.4f,  0.5f, 0.0f}, 1.0f, {}, 0.0f, {}, 1.0f};
        particles[2] = {{ 0.0f, -0.2f, 0.0f}, 1.0f, {}, 0.0f, {}, 2.0f};
        particles[3] = {{ 0.4f,  0.6f, 0.0f}, 1.0f, {}, 0.0f, {}, 3.0f};
        particles[4] = {{ 0.8f, -0.4f, 0.0f}, 1.0f, {}, 0.0f, {}, 4.0f};
        initializeGpuData(particles);
        //testGpuInt64();

        int width = 0, height = 0;
        glfwGetFramebufferSize(window, &width, &height);
        glViewport(0, 0, width, height);
        glClearColor(0.02f, 0.02f, 0.04f, 1.0f);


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
        //OctBuilder builder = OctBuilder();
        
        

#pragma region MAIN_LOOP
        while (!glfwWindowShouldClose(window)) {
            stepFindParticleAabb();

            //stepAssignMortonCodes();
            //stepSortMortonCodes();
            //stepMergeParticles();
            //stepBuildRadixTree();
            //stepScanOctreeOffsets();
            //stepScanParticleMoments();
            //stepConstructOctree();
            //stepCalculateCenterOfMass();
            //stepSwapParticleBuffers();
            //stepCalculateGravity();
            //stepIntegrateParticles();
            //stepUpdateParticleColors();
            renderParticles();
            //stepApplyBloom();
            //stepApplyToneMapping();
            glfwSwapBuffers(window);
            glfwPollEvents();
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