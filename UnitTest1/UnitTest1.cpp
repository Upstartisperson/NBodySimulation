#include "pch.h"
#include "OctBuilder.c"


using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace Tests
{
    const std::filesystem::path originalDirectory = std::filesystem::current_path();

    std::vector<Particle> genParticles(size_t, glm::vec3, glm::vec3, float, float, float, uint32_t);
    void exposeShaderPaths();
    void close();
    void setupOpenGLContext();
    uint64_t encodeMorton(const glm::vec3&, const glm::vec3&, const glm::vec3&);

	TEST_CLASS(ShaderTests)
	{
	public: 
        
		
		TEST_METHOD(AABBTest)
		{
			const int  pnum = 1e6;
            setupOpenGLContext();
            exposeShaderPaths();
            std::vector<Particle> particles = genParticles(pnum, glm::vec3(-100.0f), glm::vec3(100.0f), 0.1f, 10.0f, 10.0f, 1234);
            
            glm::vec3 expectedMin = particles.front().pos;
            glm::vec3 expectedMax = particles.front().pos;
            for (const Particle& particle : particles) {
                expectedMin = glm::min(expectedMin, particle.pos);
                expectedMax = glm::max(expectedMax, particle.pos);
            }

            OctBuilder builder;
            builder.init(particles);
            const GLuint aabbBuffer = builder.build(nullptr, 0);

            std::array<glm::vec4, 2> gpuBounds{};
            glFinish();
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, aabbBuffer);
            glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(gpuBounds), gpuBounds.data());

            Assert::AreEqual(expectedMin.x, gpuBounds[0].x, 0.00001f);
            Assert::AreEqual(expectedMin.y, gpuBounds[0].y, 0.00001f);
            Assert::AreEqual(expectedMin.z, gpuBounds[0].z, 0.00001f);
            Assert::AreEqual(expectedMax.x, gpuBounds[1].x, 0.00001f);
            Assert::AreEqual(expectedMax.y, gpuBounds[1].y, 0.00001f);
            Assert::AreEqual(expectedMax.z, gpuBounds[1].z, 0.00001f);
            
            close();
		}

        TEST_METHOD(BuildMorton) {            
            setupOpenGLContext();
            exposeShaderPaths();

            const std::vector<Particle> particles = {
                Particle{{-10.0f, -1.0f, 100.0f}, 1.0f},
                Particle{{10.0f, 3.0f, 200.0f}, 1.0f},
                Particle{{0.0f, 1.0f, 150.0f}, 1.0f}
            };

            OctBuilder builder = OctBuilder();
            builder.init(particles);
            const GLuint mortonBuffer = builder.build(nullptr, 1);
            std::array<Mcode, 3> mcodes{};
            glFinish();
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT);
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, mortonBuffer);
            glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(mcodes), mcodes.data());
            const glm::vec3 min(-10.0f, -1.0f, 100.0f);
            const glm::vec3 max(10.0f, 3.0f, 200.0f);
            const uint64_t maximumCode = (uint64_t{1} << 63) - 1;

			for (int i = 0; i < 3; ++i) {
				const uint64_t expectedCode = encodeMorton(particles[i].pos, min, max);
				Assert::AreEqual(expectedCode, mcodes[i].code);
			}   
            close();
        }

        
        TEST_METHOD(BuildMassiveMorton) {
            const int  pnum = 1e6;
            setupOpenGLContext();
            exposeShaderPaths();

            std::vector<Particle> particles = genParticles(pnum, glm::vec3(-100.0f), glm::vec3(100.0f), 0.1f, 10.0f, 10.0f, 1234);

            glm::vec3 min = particles.front().pos;
            glm::vec3 max = particles.front().pos;
            for (const Particle& particle : particles) {
                min = glm::min(min, particle.pos);
                max = glm::max(max, particle.pos);
            }

            OctBuilder builder = OctBuilder();
            builder.init(particles);
            const GLuint mortonBuffer = builder.build(nullptr, 1);
			std::vector<Mcode> mcodes(pnum);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT);
            glFinish();
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, mortonBuffer);
            glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(Mcode) * pnum, mcodes.data());

            for (int i = 0; i < pnum; ++i) {
                const uint64_t expectedCode = encodeMorton(particles[i].pos, min, max);
                Assert::AreEqual(expectedCode, mcodes[i].code);
            }
            close();
        }

        TEST_METHOD(SortTest) {
            const int pnum = 1e6;
            setupOpenGLContext();
            exposeShaderPaths();
            std::vector<Particle> particles = genParticles(pnum, glm::vec3(-100.0f), glm::vec3(100.0f), 0.1f, 10.0f, 10.0f, 1234);

            OctBuilder builder;
            builder.init(particles);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT);
            const GLuint mortonbuff = builder.build(nullptr, 2);

            std::vector<Mcode> mcodes(pnum);

            glFinish();
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, mortonbuff);
            glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(Mcode) * pnum, mcodes.data());
            
            for(int i = 1; i < pnum; i++) {
                Assert::IsTrue(mcodes[i - 1].code <= mcodes[i].code);
            }
            Assert::IsTrue(mcodes[pnum - 1].code != 0u);

            close();
        }

		TEST_METHOD(MERGE_PARTICLES) {
            const int pnum = 1e2;
			setupOpenGLContext();
			exposeShaderPaths();
			std::vector<Particle> particles = genParticles(pnum, glm::vec3(-100.0f), glm::vec3(100.0f), 0.1f, 10.0f, 10.0f, 1234);
			OctBuilder builder;
			builder.init(particles);
			const GLuint octreebuff = builder.build(nullptr, 0);
			std::array<Octnode, 2 * pnum> octnodes{};
			glFinish();
			glBindBuffer(GL_SHADER_STORAGE_BUFFER, octreebuff);
			glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(octnodes), octnodes.data());
			close();
		}

	};

    void exposeShaderPaths() {
        std::filesystem::path shaderDirectory = originalDirectory;
        while (!std::filesystem::exists(shaderDirectory / "shaders" / "aabb_1.comp") && shaderDirectory.has_parent_path())
            shaderDirectory = shaderDirectory.parent_path();
        Assert::IsTrue(std::filesystem::exists(shaderDirectory / "shaders" / "aabb_1.comp"));
        std::filesystem::current_path(shaderDirectory);
    }

    void close() {
        std::filesystem::current_path(originalDirectory);
    }

	void setupOpenGLContext() {
		Assert::IsTrue(glfwInit());
		glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
		glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
		glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
		glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
		GLFWwindow* window = glfwCreateWindow(1, 1, "OpenGL Context", nullptr, nullptr);
		Assert::IsNotNull(window);
		glfwMakeContextCurrent(window);
	}

    static uint64_t encodeMorton(const glm::vec3& position, const glm::vec3& minimum, const glm::vec3& maximum) {
        glm::dvec3 pos = position;
        glm::dvec3 min = minimum;
        glm::dvec3 max = maximum;

        glm::dvec3 extent = max - min;

        const glm::dvec3 normalized(
            extent.x > 0.0 ? std::clamp((pos.x - min.x) / extent.x, 0.0, 1.0) : 0.0,
            extent.y > 0.0 ? std::clamp((pos.y - min.y) / extent.y, 0.0, 1.0) : 0.0,
            extent.z > 0.0 ? std::clamp((pos.z - min.z) / extent.z, 0.0, 1.0) : 0.0);

        glm::uvec3 coordinate = glm::uvec3(glm::floor(normalized * 2097151.0));

        uint64_t code = 0;
        for (uint32_t bit = 0; bit < 21; ++bit)
        {
            code |= static_cast<uint64_t>((coordinate.x >> bit) & 1u) << (3 * bit);
            code |= static_cast<uint64_t>((coordinate.y >> bit) & 1u) << (3 * bit + 1);
            code |= static_cast<uint64_t>((coordinate.z >> bit) & 1u) << (3 * bit + 2);
        }

        return code;
    }

    std::vector<Particle> genParticles(
        size_t count,
        glm::vec3 minPos = glm::vec3(-100.0f),
        glm::vec3 maxPos = glm::vec3(100.0f),
        float minMass = 0.1f,
        float maxMass = 10.0f,
        float maxVelocity = 10.0f,
        uint32_t seed = std::random_device{}()
    ) {
        std::mt19937 rng(seed);

        std::uniform_real_distribution<float> posX(minPos.x, maxPos.x);
        std::uniform_real_distribution<float> posY(minPos.y, maxPos.y);
        std::uniform_real_distribution<float> posZ(minPos.z, maxPos.z);

        std::uniform_real_distribution<float> massDist(minMass, maxMass);

        std::uniform_real_distribution<float> velDist(
            -maxVelocity, maxVelocity
        );

        std::vector<Particle> particles;
        particles.reserve(count);

        for (size_t i = 0; i < count; i++) {

            Particle p{};

            // Position
            p.pos = glm::vec3(
                posX(rng),
                posY(rng),
                posZ(rng)
            );

            // Mass (positive means active)
            p.mass = massDist(rng);

            // Velocity
            p.vel = glm::vec3(
                velDist(rng),
                velDist(rng),
                velDist(rng)
            );

            // Energy
            p.E = 0.0f;

            // Acceleration
            p.acc = glm::vec3(0.0f);

            // Octree ID (unassigned)
            p.oId = -1.0f;

            particles.push_back(p);
        }

        return particles;
    }


    
}
