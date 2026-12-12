#define NOMINMAX
#include <array>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <string_view>
#include <unordered_map>

#include "utils.h"
#include "ShaderMethods.hpp"

namespace {
enum class Stage : std::size_t {
    Bounds, Morton, Sort, Compact, Radix, Offsets, Octree, Moments,
    Gravity, Integrate, Count
};
constexpr std::array stageNames{"bounds", "morton", "sort", "compact", "radix",
    "offsets", "octree", "moments", "gravity", "integrate"};
constexpr auto stageCount = static_cast<std::size_t>(Stage::Count);
using Clock = std::chrono::steady_clock;

struct Profile {
    std::array<GLuint, stageCount + 2> queries{};
    std::array<int, stageCount> stages{};
    std::size_t used = 0;
    Clock::time_point start;

    Profile() { glGenQueries(static_cast<GLsizei>(queries.size()), queries.data()); }
    ~Profile() { glDeleteQueries(static_cast<GLsizei>(queries.size()), queries.data()); }

    void begin() {
        used = 0;
        start = Clock::now();
        glQueryCounter(queries[0], GL_TIMESTAMP);
    }

    void enter(Stage stage) {
        const auto index = static_cast<int>(stage);
        if (used > 0 && stages[used - 1] == index) return;
        if (used >= stages.size() || (used > 0 && stages[used - 1] > index)) {
            throw std::runtime_error("Unexpected order of benchmark stages.");
        }
        if (used > 0) glQueryCounter(queries[used], GL_TIMESTAMP);
        stages[used++] = index;
    }

    struct Result {
        double wallMs;
        double gpuMs;
        std::array<double, stageCount> stageMs{};
    };

    Result end() const {
        if (used != stageCount && used != 2) throw std::runtime_error("Incomplete profiling.");
        glQueryCounter(queries[used], GL_TIMESTAMP);
        glFinish();
        Result result{std::chrono::duration<double, std::milli>(Clock::now() - start).count(), 0};
        GLuint64 previous = 0;
        glGetQueryObjectui64v(queries[0], GL_QUERY_RESULT, &previous);
        const GLuint64 first = previous;
        for (std::size_t i = 0; i < used; ++i) {
            GLuint64 next = 0;
            glGetQueryObjectui64v(queries[i + 1], GL_QUERY_RESULT, &next);
            if (next < previous) throw std::runtime_error("GPU timestamps went backwards.");
            result.stageMs[stages[i]] = static_cast<double>(next - previous) * 1e-6;
            previous = next;
        }
        result.gpuMs = static_cast<double>(previous - first) * 1e-6;
        if (result.gpuMs <= 0) throw std::runtime_error("Invalid GPU timestamps.");
        return result;
    }
};

Profile* activeProfile = nullptr;
std::unordered_map<GLuint, Stage> programStages;

// Group the existing compute programs into the stages of OctBuilder::build.
// The shared scan programs inherit the stage that invoked them.
GLuint profileCreateProgram(GLenum type, const std::string& path) {
    const GLuint program = createProgram(type, path);
    const std::string_view name(path);
    if (name.starts_with("shaders/AABB/")) programStages[program] = Stage::Bounds;
    else if (name.starts_with("shaders/Morton/")) programStages[program] = Stage::Morton;
    else if (name.starts_with("shaders/RadixSort/")) programStages[program] = Stage::Sort;
    else if (name.starts_with("shaders/Compaction/")) programStages[program] = Stage::Compact;
    else if (name.ends_with("/InodeConstruction.comp")) programStages[program] = Stage::Radix;
    else if (name.ends_with("/CalcInodeEdgeLength.comp")) programStages[program] = Stage::Offsets;
    else if (name.ends_with("/BuildOctTree.comp")) programStages[program] = Stage::Octree;
    else if (name.ends_with("/InitMoments.comp") || name.ends_with("/CalcOctMass.comp"))
        programStages[program] = Stage::Moments;
    else if (name.ends_with("Gravity.comp")) programStages[program] = Stage::Gravity;
    else if (name.ends_with("/velocityVerlet.comp")) programStages[program] = Stage::Integrate;
    return program;
}

void profileUseProgram(GLuint program) {
    if (activeProfile) {
        const auto found = programStages.find(program);
        if (found != programStages.end()) activeProfile->enter(found->second);
    }
    glUseProgram(program);
}

void profileClearBuffer(GLuint buffer, GLenum internalFormat, GLenum format, GLenum type, const void* data) {
    if (activeProfile) activeProfile->enter(Stage::Octree);
    glClearNamedBufferData(buffer, internalFormat, format, type, data);
}
}

// Intercept stage boundaries in this executable only.
#undef glUseProgram
#undef glClearNamedBufferData
#define glUseProgram profileUseProgram
#define glClearNamedBufferData profileClearBuffer
#define createProgram profileCreateProgram
#include "Simulation.cpp"
#undef createProgram
#undef glClearNamedBufferData
#include "GenerateParticles.cpp"

namespace {
struct Context {
    GLFWwindow* window = nullptr;
    Context() {
        glfwSetErrorCallback(errorCallback);
        if (!glfwInit()) throw std::runtime_error("GLFW initialization failed.");
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
        glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
        window = glfwCreateWindow(1, 1, "Gravity benchmark", nullptr, nullptr);
        if (!window) {
            glfwTerminate();
            throw std::runtime_error("OpenGL 4.6 context creation failed.");
        }
        glfwMakeContextCurrent(window);
    }
    ~Context() {
        glfwDestroyWindow(window);
        glfwTerminate();
    }
};

void checkGl() {
    const auto error = glGetError();
    if (error != GL_NO_ERROR) throw std::runtime_error("OpenGL error " + std::to_string(error));
    if (glGetGraphicsResetStatus != nullptr && glGetGraphicsResetStatus() != GL_NO_ERROR)
        throw std::runtime_error("OpenGL context reset.");
}

void exactGravity(Simulation& sim, GLuint batchGroups, GLint offsetLocation) {
    glUseProgram(sim.simPrograms[0]);
    const GLuint groups = (static_cast<GLuint>(sim.pnum) + WORK_GROUP_SIZE - 1) / WORK_GROUP_SIZE;
    for (GLuint first = 0; first < groups; first += batchGroups) {
        glUniform1ui(offsetLocation, first * WORK_GROUP_SIZE);
        glDispatchCompute(std::min(batchGroups, groups - first), 1, 1);
        if (batchGroups < groups) glFlush();
    }
    glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
}

void checkState(const Simulation& sim, bool exact) {
    SimInfo info{};
    glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
    glGetNamedBufferSubData(sim.buffers->bufferSize, 0, sizeof(info), &info);
    if (info.pnum == 0 || info.pnum > static_cast<GLuint>(sim.pnum) ||
        (exact ? info.pnum != static_cast<GLuint>(sim.pnum) : info.octnum == 0)) {
        throw std::runtime_error("Unexpected particle or octree count after simulation.");
    }
    std::vector<glm::vec4> acc(info.pnum);
    glGetNamedBufferSubData(sim.buffers->scanDataBuffer, 0, acc.size() * sizeof(acc[0]), acc.data());
    bool nonzero = false;
    for (const auto& v : acc) {
        if (!std::isfinite(v.x) || !std::isfinite(v.y) || !std::isfinite(v.z))
            throw std::runtime_error("Nonfinite acceleration after simulation.");
        nonzero |= v.x != 0 || v.y != 0 || v.z != 0;
    }
    if (!nonzero) throw std::runtime_error("No gravitational acceleration was computed.");
    std::cerr << "  Final active particles " << info.pnum << ", octree nodes " << info.octnum << '\n';
}

void runCase(std::ostream& out, bool exact, int n, int frames, int warmups, GLuint batchGroups) {
    constexpr float gravity = 1.0f;
    auto particles = GenerateParticles(42).genGalaxy(15, n, 1e8f, 1e6f, 7e5f, gravity);
    Simulation sim(n, 5.0f, gravity, 1e-2f, 10.0f);
    const GLint offsetLocation = glGetUniformLocation(sim.simPrograms[0], "targetOffset");
    const char* method = exact ? "All pairs" : "Barnes-Hut";
    std::cerr << method << ", N=" << n << ", " << frames << " timed frames after "
              << warmups << " warm-up frames\n";
    if (exact) {
        if (offsetLocation < 0) throw std::runtime_error("Missing all-pairs batch offset uniform.");
        sim.builder.init(particles);
        // The shared integrator reads root COM. Exact gravity has no tree and
        // evolves in the original frame, so provide a zero origin shift.
        const glm::vec4 origin(0.0f);
        glNamedBufferSubData(sim.buffers->octnodeBuffer, 0, sizeof(origin), &origin);
        // Seed previous acceleration in the first warm-up frame.
    } else {
        sim.init(particles);
    }

    const auto step = [&] {
        if (!exact) sim.stepSim();
        else if (batchGroups >= (static_cast<GLuint>(n) + WORK_GROUP_SIZE - 1) / WORK_GROUP_SIZE)
            sim.stepAllpairs();
        else {
            exactGravity(sim, batchGroups, offsetLocation);
            sim.updatePositions();
        }
    };

    for (int i = 0; i < warmups; ++i) {
        if (exact && i == 0) {
            exactGravity(sim, batchGroups, offsetLocation);
            sim.updateAcceleration();
            sim.updatePositions();
        } else {
            step();
        }
        glFinish();
        checkGl();
    }
    std::cerr << "  Warm-up complete\n";

    Profile profile;
    for (int i = 0; i < frames; ++i) {
        profile.begin();
        activeProfile = &profile;
        step();
        activeProfile = nullptr;
        const auto result = profile.end();
        checkGl();
        out << method << ',' << n << ',' << i + 1 << ',' << result.wallMs << ',' << result.gpuMs;
        for (const double time : result.stageMs) out << ',' << time;
        out << '\n' << std::flush;
        if (i == 0 || (i + 1) % 10 == 0 || i + 1 == frames)
            std::cerr << "  frame " << i + 1 << " GPU " << result.gpuMs << " ms\n";
    }
    checkState(sim, exact);
    sim.cleanup();
}
}

int main(int argc, char** argv) {
    try {
        if (argc != 7) {
            std::cerr << "Usage: gravity_benchmark bh|exact particles frames warmups batch_groups output.csv\n";
            return 2;
        }
        const std::string_view method(argv[1]);
        const int n = std::stoi(argv[2]);
        const int frames = std::stoi(argv[3]);
        const int warmups = std::stoi(argv[4]);
        const int batchGroups = std::stoi(argv[5]);
        if ((method != "bh" && method != "exact") || n < 2 || n > 1048576 ||
            frames < 1 || warmups < 1 || batchGroups < 1)
            throw std::invalid_argument("Invalid benchmark options.");

        Context context;
        printOpenGLCapabilities();
        std::ofstream output(argv[6]);
        if (!output) throw std::runtime_error("Cannot open the timing CSV.");
        output.exceptions(std::ios::failbit | std::ios::badbit);
        output << std::fixed << std::setprecision(6)
               << "method,N,frame,wall_ms,gpu_ms";
        for (const char* stage : stageNames) output << ',' << stage << "_ms";
        output << '\n';
        runCase(output, method == "exact", n, frames, warmups, static_cast<GLuint>(batchGroups));
    } catch (const std::exception& e) {
        std::cerr << e.what() << '\n';
        return 1;
    }
}
