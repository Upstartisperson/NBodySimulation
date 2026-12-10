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
//#include "OctBuilder.c"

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




void initializeGpuData(std::vector<Particle> particles) {
    //AABBWorkgroupSize
    //pnum = static_cast<int>(particles.size());
    //GLuint aabbWGnum = (static_cast<GLuint>(pnum) + AABBWorkgroupSize - 1) / AABBWorkgroupSize;

    //uint = aabbPartialNum = (pnum + AABBWorkgroupSize - 1) / AABBWorkgroupSize; //chaeck if need both

    // Main Buffers
    GLuint pnum = static_cast<GLuint>(particles.size());
    createBuffer(buffers.bufferSize, sizeof(GLuint), &pnum);
    createBuffer(buffers.particleBuffers[0], sizeof(Particle) * pnum, particles.data());
    createBuffer(buffers.particleBuffers[1], sizeof(Particle) * pnum);
    createBuffer(buffers.aabbBuffer, sizeof(GLuint) * 8);
    createBuffer(buffers.mortonBuffer[0], sizeof(Mcode) * pnum);
    createBuffer(buffers.mortonBuffer[1], sizeof(Mcode) * pnum);
    createBuffer(buffers.inodeBuffer, sizeof(Inode) * (pnum - 1));
    //createBuffer(buffers.octnodeBuffer, sizeof(Octnode) * calcOctBounds(pnum));
    createBuffer(buffers.scanDataBuffer, sizeof(GLuint) * pnum);
    createBuffer(buffers.momentBuffer, sizeof(glm::vec4) * pnum);
    createBuffer(buffers.momentBuffer, sizeof(glm::vec4) * pnum);

    // AABB scratch buffers
    //createBuffer(buffers.aabbPartial, sizeof(GLuint) * 8 * pnum); //wrong

    // Radix scratch buffers
    //createBuffer(buffers.radixHist, sizeof(GLuint) * 256 * aabbWGnum);
    //createBuffer(buffers.radixTileOffsets, sizeof(GLuint) * 256 * aabbWGnum);
    //createBuffer(buffers.radixTotals, sizeof(GLuint) * 256);
    //createBuffer(buffers.radixBases, sizeof(GLuint) * 256);

    glGenVertexArrays(1, &vertexArray);
    particleInput = 0;
    bindMainBuffers(buffers, particleInput, 0);
}

void dispatch(GLuint program, GLuint itemCount = MaxParticles) {
    glUseProgram(program);
    bindMainBuffers(buffers, particleInput, 0);
    glDispatchCompute(std::max(1u, (itemCount + WorkgroupSize - 1) / WorkgroupSize), 1, 1);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_VERTEX_ATTRIB_ARRAY_BARRIER_BIT);
}

void stepFindParticleAabb() {
    const std::array<GLuint, 8> initialBounds = {
        0xff800000u, 0xff800000u, 0xff800000u, 0u,
        0x00800000u, 0x00800000u, 0x00800000u, 0u
    };
    glBindBuffer(GL_SHADER_STORAGE_BUFFER, buffers.aabbBuffer);
    glBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(initialBounds), initialBounds.data());

    glUseProgram(computePrograms[0]);
    bindMainBuffers(buffers, particleInput, 0);
    const GLint particleCountLocation = glGetUniformLocation(computePrograms[0], "particleCount");
    if (particleCountLocation >= 0)
        glUniform1ui(particleCountLocation, activeParticles);
    glDispatchCompute(std::max(1u, (activeParticles + WorkgroupSize - 1) / WorkgroupSize), 1, 1);
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);

    //test

    


}

void stepAssignMortonCodes() { dispatch(computePrograms[1]); }
void stepSortMortonCodes() { dispatch(computePrograms[2]); }
void stepMergeParticles() { dispatch(computePrograms[3]); }
void stepBuildRadixTree() { dispatch(computePrograms[4]); }
void stepScanOctreeOffsets() { dispatch(computePrograms[5]); }
void stepScanParticleMoments() { dispatch(computePrograms[6]); }
void stepConstructOctree() { dispatch(computePrograms[7]); }
void stepCalculateCenterOfMass() { dispatch(computePrograms[8]); }

void stepSwapParticleBuffers() {
    particleInput = 1 - particleInput;
    bindMainBuffers(buffers, particleInput, 0);
}

void stepCalculateGravity() { dispatch(computePrograms[9]); }
void stepIntegrateParticles() { dispatch(computePrograms[10]); }
void stepUpdateParticleColors() { dispatch(computePrograms[11]); }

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
        for (std::size_t i = 0; i < ComputeShaderCount; ++i)
            computePrograms[i] = createProgram(GL_COMPUTE_SHADER, computeShaderFiles[i]);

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