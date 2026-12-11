#include "pch.h"
#include "OctBuilder.c"
#include "KarrasReference.h"

#include <bit>


using namespace Microsoft::VisualStudio::CppUnitTestFramework;

namespace Tests
{

    struct CpuMergeResult {
        std::vector<Particle> particles;
        std::vector<Mcode> mcodes;
    };

    static CpuMergeResult sortAndMergeParticlesCPU(const std::vector<Particle>& input);

    const std::filesystem::path originalDirectory = std::filesystem::current_path();

    std::vector<Particle> genParticles(size_t, glm::vec3, glm::vec3, float, float, float, uint32_t);
    void exposeShaderPaths();
    void close();
    void setupOpenGLContext();
    uint64_t encodeMorton(const glm::vec3&, const glm::vec3&, const glm::vec3&);

	TEST_CLASS(ShaderTests)
	{
	public: 

        TEST_METHOD(BuildKarrasReference)
        {
            const std::vector<Mcode> mcodes = {
                Mcode{0x0000000000000000ull, 0u, 0u},
                Mcode{0x0000000000000000ull, 1u, 0u},
                Mcode{0x0000000000000001ull, 2u, 0u},
                Mcode{0x1000000000000000ull, 3u, 0u},
                Mcode{0x7000000000000000ull, 4u, 0u}
            };

            const std::vector<Inode> inodes = KarrasReference::build(mcodes);

            Assert::IsTrue(KarrasReference::validate(inodes, mcodes.size()));
            Assert::AreEqual(static_cast<UINT32>(KarrasReference::NoInternalNode), inodes[0].aId);
            Assert::AreEqual(static_cast<UINT32>(0), inodes[0].mRange[0]);
            Assert::AreEqual(static_cast<UINT32>(4), inodes[0].mRange[1]);
            Assert::AreEqual(static_cast<UINT32>(63), inodes[1].delta);
            Assert::AreEqual(static_cast<UINT32>(0), inodes[1].mRange[0]);
            Assert::AreEqual(static_cast<UINT32>(1), inodes[1].mRange[1]);
        }
        
		

        TEST_METHOD(BuildRadixInodesAndScanOctreeOffsets)
        {
            const size_t particleCount = 2049;
            auto particles = genParticles(particleCount, glm::vec3(-100.0f), glm::vec3(100.0f),
                                          0.1f, 10.0f, 10.0f, 1234);
            particles.push_back(particles.front());
            particles.push_back(particles[particleCount / 2]);
            particles.push_back(particles[particleCount - 1]);

            const CpuMergeResult merged = sortAndMergeParticlesCPU(particles);
            const std::vector<Inode> expectedNodes = KarrasReference::build(merged.mcodes);
            Assert::AreEqual(particleCount, merged.mcodes.size());
            Assert::IsTrue(KarrasReference::validate(expectedNodes, merged.mcodes.size()));

            setupOpenGLContext();
            struct ContextCleanup {
                ~ContextCleanup() { Tests::close(); }
            } cleanup;
            exposeShaderPaths();

            OctBuilder builder;
            builder.init(particles);
            const GLuint scanBuffer = builder.build(5);
            const GLuint nodeCount = static_cast<GLuint>(expectedNodes.size());

            glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
            BufferSize sizes{};
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, builder.buffers.bufferSize);
            glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(sizes), &sizes);
            Assert::AreEqual(static_cast<GLuint>(merged.mcodes.size()), sizes.pnum);

            std::vector<Inode> actualNodes(nodeCount);
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, builder.buffers.inodeBuffer);
            glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, actualNodes.size() * sizeof(Inode), actualNodes.data());
            Assert::IsTrue(KarrasReference::equal(actualNodes, expectedNodes),
                           L"GPU radix nodes differ from the CPU reference.");

            glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
            std::vector<GLuint> actualOffsets(nodeCount);
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, scanBuffer);
            glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, actualOffsets.size() * sizeof(GLuint), actualOffsets.data());

            const auto childDepth = [&](UINT32 childIndex) {
                return childIndex == KarrasReference::NoInternalNode ? 21u : expectedNodes[childIndex].delta / 3u;
            };
            GLuint expectedOffset = 0;
            for (size_t i = 0; i < expectedNodes.size(); ++i) {
                const std::wstring message = L"Exclusive octree offset for internal node " + std::to_wstring(i);
                Assert::AreEqual(expectedOffset, actualOffsets[i], message.c_str());
                const Inode& node = expectedNodes[i];
                const GLuint parentDepth = node.delta / 3u;
                expectedOffset += static_cast<GLuint>(childDepth(node.lId) > parentDepth)
                                + static_cast<GLuint>(childDepth(node.rId) > parentDepth);
            }
            Assert::AreEqual(static_cast<GLenum>(GL_NO_ERROR), glGetError());
        }

        TEST_METHOD(BarnesHutGravityMatchesDirectGravity)
        {
            constexpr size_t particleCount = 1057;
            auto particles = genParticles(particleCount, glm::vec3(-100.0f), glm::vec3(100.0f),
                                          0.1f, 10.0f, 0.0f, 732);
            particles.push_back(particles.front());
            particles.push_back(particles.back());

            setupOpenGLContext();
            struct ContextCleanup {
                ~ContextCleanup() { Tests::close(); }
            } cleanup;
            exposeShaderPaths();

            OctBuilder builder;
            builder.init(particles);
            const GLuint accelerationBuffer = builder.build(8);
            const auto readAccelerations = [&] {
                glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
                std::vector<glm::vec4> values(particleCount);
                glBindBuffer(GL_SHADER_STORAGE_BUFFER, accelerationBuffer);
                glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, values.size() * sizeof(glm::vec4), values.data());
                return values;
            };
            const auto approximate = readAccelerations();

            Octnode root{};
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, builder.buffers.octnodeBuffer);
            glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(root), &root);
            double totalMass = 0.0;
            glm::dvec3 weightedPosition(0.0);
            for (const Particle& particle : particles) {
                totalMass += particle.mass;
                weightedPosition += glm::dvec3(particle.pos) * static_cast<double>(particle.mass);
            }
            Assert::AreEqual(static_cast<float>(totalMass), root.com.w, 0.01f);
            Assert::IsTrue(glm::length(glm::vec3(root.com) - glm::vec3(weightedPosition / totalMass)) < 0.001f);

            builder.calculateGravity(0.0f);
            const auto exact = readAccelerations();
            const GLuint directProgram = createProgram(GL_COMPUTE_SHADER, "shaders/Simulation/allPairsGravity.comp");
            glUseProgram(directProgram);
            glDispatchCompute(static_cast<GLuint>((particles.size() + 255u) / 256u), 1, 1);
            const auto direct = readAccelerations();
            glDeleteProgram(directProgram);

            double approximateErrorSquared = 0.0;
            double directNormSquared = 0.0;
            for (size_t i = 0; i < direct.size(); ++i) {
                const glm::vec3 reference(direct[i]);
                const float tolerance = 0.00001f + 0.00005f * glm::length(reference);
                Assert::IsTrue(glm::length(glm::vec3(exact[i]) - reference) <= tolerance,
                               L"The fully opened tree must match direct gravity.");
                const glm::vec3 error = glm::vec3(approximate[i]) - reference;
                approximateErrorSquared += glm::dot(error, error);
                directNormSquared += glm::dot(reference, reference);
            }
            Assert::IsTrue(approximateErrorSquared > 0.0 && approximateErrorSquared < 0.0036 * directNormSquared,
                           L"The default opening angle should approximate the force within 6% RMS.");
            Assert::AreEqual(static_cast<GLenum>(GL_NO_ERROR), glGetError());
        }


        TEST_METHOD(BuildOctreeShaderSpeed) {
            const int pnum = 1e5;//30000;//1e5;
            setupOpenGLContext();
            exposeShaderPaths();
            std::vector<Particle> particles = genParticles(pnum, glm::vec3(-100.0f), glm::vec3(100.0f), 0.1f, 10.0f, 10.0f, 1234);

            OctBuilder builder;
            builder.init(particles);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT);
            for (int i = 0; i < 1000; i++) {
                builder.build(6);
                glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT);
            }
            
            glFinish();
            Assert::IsTrue(TRUE);
            close();
        }


        TEST_METHOD(BuildOctree)
        {
            constexpr unsigned maxDepth = 21;

            setupOpenGLContext();
            struct ContextCleanup {
                ~ContextCleanup() { Tests::close(); }
            } cleanup;
            exposeShaderPaths();

            const auto checkTree = [&](const std::vector<Particle>& particles, size_t expectedLeafCount) {
                const CpuMergeResult merged = sortAndMergeParticlesCPU(particles);
                Assert::AreEqual(expectedLeafCount, merged.mcodes.size());

                OctBuilder builder;
                builder.init(particles);
                const GLuint octreeBuffer = builder.build(6);

                glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
                BufferSize sizes{};
                glBindBuffer(GL_SHADER_STORAGE_BUFFER, builder.buffers.bufferSize);
                glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(sizes), &sizes);
                Assert::AreEqual(static_cast<GLuint>(expectedLeafCount), sizes.pnum);
                Assert::IsTrue(sizes.octnum > 0 && sizes.octnum <= 2 * expectedLeafCount - 1,
                               L"Octree node count is outside the possible range.");

                std::vector<Octnode> nodes(sizes.octnum);
                glBindBuffer(GL_SHADER_STORAGE_BUFFER, octreeBuffer);
                glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, nodes.size() * sizeof(Octnode), nodes.data());
                std::vector<GLuint> links(sizes.octnum - 1u);

                if (!links.empty()) {
                    glBindBuffer(GL_SHADER_STORAGE_BUFFER, builder.buffers.octChildBuffer);
                    glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, links.size() * sizeof(GLuint), links.data());
                }
                Assert::AreEqual(static_cast<GLenum>(GL_NO_ERROR), glGetError());

                size_t nextChildBase = 0;
                for (const Octnode& node : nodes) {
                    Assert::AreEqual(nextChildBase, static_cast<size_t>(node.childBase),
                                     L"Child links must be packed in node order.");
                    nextChildBase += std::popcount(node.metadata & 0xffu);
                }
                Assert::AreEqual(links.size(), nextChildBase);

                std::vector<bool> visited(nodes.size());
                size_t visitedCount = 0;
                const auto checkNode = [&](auto&& self, GLuint index, UINT32 first, UINT32 last) -> void {
                    Assert::IsTrue(index < nodes.size(), L"An occupied octant has an invalid child index.");
                    Assert::IsFalse(visited[index], L"A child node is shared or the tree contains a cycle.");
                    visited[index] = true;
                    ++visitedCount;

                    const Octnode& node = nodes[index];
                    Assert::AreEqual(first, node.mRange[0], L"First Morton index is incorrect.");
                    Assert::AreEqual(last, node.mRange[1], L"Last Morton index is incorrect.");
                    const UINT64 differingBits = merged.mcodes[first].code ^ merged.mcodes[last].code;
                    const unsigned expectedDepth = first == last
                        ? (index == 0 ? 0u : maxDepth)
                        : (static_cast<unsigned>(std::countl_zero(differingBits)) - 1u) / 3u;
                    const unsigned depth = (node.metadata >> 8u) & 0xffu;
                    const GLuint mask = node.metadata & 0xffu;
                    Assert::AreEqual(expectedDepth, depth, L"Compressed nodes retain their spatial depth.");
                    if (first == last) {
                        Assert::AreEqual(0u, mask, L"A leaf has no children.");
                        return;
                    }

                    const unsigned shift = 3 * (maxDepth - depth - 1);
                    UINT32 next = first;
                    GLuint expectedMask = 0;
                    GLuint link = node.childBase;
                    for (GLuint slot = 0; slot < 8; ++slot) {
                        const UINT32 begin = next;
                        while (next <= last && ((merged.mcodes[next].code >> shift) & 7u) == slot) ++next;
                        if (begin == next) continue;

                        expectedMask |= 1u << slot;
                        Assert::IsTrue(link < links.size(), L"A child link is outside the packed buffer.");
                        self(self, links[link++], begin, next - 1);
                    }
                    Assert::AreEqual(last + 1u, next);
                    Assert::AreEqual(expectedMask, mask, L"The child mask must match the CPU partition.");
                    Assert::IsTrue(std::popcount(mask) > 1, L"An internal node must have more than one child.");
                };

                checkNode(checkNode, 0, 0, sizes.pnum - 1);
                Assert::AreEqual(nodes.size(), visitedCount, L"The octree has unreachable nodes.");
            };

            const size_t particleCount = 2049;
            auto particles = genParticles(particleCount, glm::vec3(-100.0f), glm::vec3(100.0f),
                                          0.1f, 10.0f, 10.0f, 731);
            particles.push_back(particles.front());
            particles.push_back(particles[particleCount / 2]);
            particles.push_back(particles[particleCount - 1]);
            checkTree(particles, particleCount);

            // Compaction can leave a singleton even when the input has several particles.
            checkTree(std::vector<Particle>(3, particles.front()), 1);
        }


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
            const GLuint aabbBuffer = builder.build(0);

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
            const GLuint mortonBuffer = builder.build(1);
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
            const GLuint mortonBuffer = builder.build(1);
			std::vector<Mcode> mcodes(pnum);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT);
            glFinish();
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, mortonBuffer);
            glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(Mcode) * pnum, mcodes.data());

            for (int i = 0; i < pnum; ++i) {
                const uint64_t expectedCode = encodeMorton(particles[i].pos, min, max);
                //const uint64_t actualCode = mcodes[i].code;
				//double err = std::abs(double(expectedCode - actualCode)) / double(expectedCode) * 100;
                //Assert::IsTrue(err == 0);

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
            const GLuint mortonbuff = builder.build(2);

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

        TEST_METHOD(PrefixSumUint) {
            const int pnum = 1e6;
            setupOpenGLContext();
            exposeShaderPaths();


            std::vector<UINT> num(pnum);

            for (int i = 0; i < pnum; i++) {
                num[i] = 1;
            }
            
            GLuint uintBuffer;
            GLuint scrachBuffer;

			createBuffer(uintBuffer, sizeof(UINT) * pnum, num.data());
            createBuffer(scrachBuffer, sizeof(UINT) * pnum, nullptr);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT);
            
			OctBuilder builder = OctBuilder();

            builder.exclusiveScanInPlace(uintBuffer, scrachBuffer, pnum, builder.scanUint);

            glFinish();
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, uintBuffer);
            glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(UINT) * pnum, num.data());

            for (GLuint i = 0; i < pnum; i++) {
                Assert::AreEqual(num[i], i);
            }

            close();
        }

        TEST_METHOD(PrefixSumVec4) {
            const int pnum = 1e6;
            setupOpenGLContext();
            exposeShaderPaths();

            std::vector<glm::vec4> vecs(pnum);

            for (int i = 0; i < pnum; i++) {
                vecs[i] = glm::vec4(1.0);
            }

            GLuint vec4Buffer;
            GLuint scrachBuffer;

            createBuffer(vec4Buffer, sizeof(glm::vec4) * pnum, vecs.data());
            createBuffer(scrachBuffer, sizeof(glm::vec4) * pnum, nullptr);
            glMemoryBarrier(GL_SHADER_STORAGE_BARRIER_BIT | GL_BUFFER_UPDATE_BARRIER_BIT);

            OctBuilder builder = OctBuilder();

            builder.exclusiveScanInPlace(vec4Buffer, scrachBuffer, pnum, builder.scanVec4);

            glFinish();
            glBindBuffer(GL_SHADER_STORAGE_BUFFER, vec4Buffer);
            glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(glm::vec4) * pnum, vecs.data());

            for (int i = 0; i < pnum; i++) {
                Assert::AreEqual(vecs[i].x, (float)i);
                Assert::AreEqual(vecs[i].y, (float)i);
                Assert::AreEqual(vecs[i].z, (float)i);
            }

            close();
        }

		TEST_METHOD(MERGE_PARTICLES) {
            const int pnum = 1e1;
            const int pnumUnmerged = pnum + 10 * 3;
			setupOpenGLContext();
			exposeShaderPaths();
			std::vector<Particle> particles = genParticles(pnum, glm::vec3(-100.0f), glm::vec3(100.0f), 0.1f, 10.0f, 10.0f, 1234);
            
			for (int i = 0; i < 10; i++) {
                particles.push_back(particles[0]);
                particles.push_back(particles[pnum / 2]);
                particles.push_back(particles[pnum - 1]);
			}


			OctBuilder builder;
			builder.init(particles);
			const GLuint pbuff = builder.build(3);
			std::vector<Particle> mergedParticles(pnum);
			glFinish();
			glBindBuffer(GL_SHADER_STORAGE_BUFFER, pbuff);
			glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(Particle) * pnum, mergedParticles.data());

            //std::vector<UINT> scanData(pnumUnmerged);
            //glBindBuffer(GL_SHADER_STORAGE_BUFFER, builder.buffers.scanDataBuffer);
            //glGetBufferSubData(GL_SHADER_STORAGE_BUFFER, 0, sizeof(UINT) * pnumUnmerged, scanData.data());

            CpuMergeResult expected = sortAndMergeParticlesCPU(particles);

            Assert::AreEqual(expected.particles.size(), expected.mcodes.size());

            for (size_t i = 1; i < expected.mcodes.size(); ++i) {
                Assert::IsTrue(expected.mcodes[i - 1].code < expected.mcodes[i].code);
            }


			for (int i = 0; i < pnum; i++) {

                //float err = glm::length(mergedParticles[i].pos - expected.particles[i].pos);
				
				Assert::IsTrue(glm::length(mergedParticles[i].pos - expected.particles[i].pos) < 1e-4f);
                Assert::IsTrue(glm::length(mergedParticles[i].vel - expected.particles[i].vel) < 1e-4f);
                Assert::IsTrue(std::abs(mergedParticles[i].mass - expected.particles[i].mass) < 1e-4f);
                Assert::IsTrue(std::abs(mergedParticles[i].E - expected.particles[i].E) < 1e-2f);
			}



			close();
		}

	};



    void exposeShaderPaths() {
        std::filesystem::path shaderDirectory = originalDirectory;
        while (!std::filesystem::exists(shaderDirectory / computeShaderFiles[0]) && shaderDirectory != shaderDirectory.root_path())
            shaderDirectory = shaderDirectory.parent_path();
        Assert::IsTrue(std::filesystem::exists(shaderDirectory / computeShaderFiles[0]));
        std::filesystem::current_path(shaderDirectory);
    }

    void close() {
        std::filesystem::current_path(originalDirectory);
    }

	void setupOpenGLContext() {
		Assert::IsTrue(glfwInit());
		glfwWindowHint(GLFW_VISIBLE, GLFW_FALSE);
		glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 4);
		glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 6);
		glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
		GLFWwindow* window = glfwCreateWindow(1, 1, "OpenGL Context", nullptr, nullptr);
		Assert::IsNotNull(window);
		glfwMakeContextCurrent(window);
	}

    static uint64_t encodeMorton(const glm::vec3& position, const glm::vec3& minimum, const glm::vec3& maximum) {
        glm::vec3 pos = position;
        glm::vec3 min = minimum;
        glm::vec3 max = maximum;

        glm::vec3 extent = max - min;

		float maxx_val = 2097151.0f; // 2^21 - 1

		glm::vec3 scale = maxx_val / extent;



        //const glm::vec3 normalized(
        //    extent.x > 0.0f ? std::clamp((pos.x - min.x) / extent.x, 0.0f, 1.0f) : 0.0f,
        //    extent.y > 0.0f ? std::clamp((pos.y - min.y) / extent.y, 0.0f, 1.0f) : 0.0f,
        //    extent.z > 0.0f ? std::clamp((pos.z - min.z) / extent.z, 0.0f, 1.0f) : 0.0f);

        const glm::uvec3 coordinate(
            extent.x > 0.0f ? std::clamp((pos.x - min.x) * scale.x, 0.0f, maxx_val) : 0.0f,
            extent.y > 0.0f ? std::clamp((pos.y - min.y) * scale.y, 0.0f, maxx_val) : 0.0f,
            extent.z > 0.0f ? std::clamp((pos.z - min.z) * scale.z, 0.0f, maxx_val) : 0.0f);

        //glm::uvec3 coordinate = glm::uvec3(glm::floor(normalized * 2097151.0f));
            
		//glm::uvec3 coordinate = glm::uvec3(glm::floor(clamp((pos - min) * scale));)

        uint64_t code = 0;
        for (uint32_t bit = 0; bit < 21; ++bit)
        {
            code |= static_cast<uint64_t>((coordinate.x >> bit) & 1u) << (3 * bit);
            code |= static_cast<uint64_t>((coordinate.y >> bit) & 1u) << (3 * bit + 1);
            code |= static_cast<uint64_t>((coordinate.z >> bit) & 1u) << (3 * bit + 2);
        }

        return code;
    }

    static CpuMergeResult sortAndMergeParticlesCPU(const std::vector<Particle>& input) {
        CpuMergeResult result;
        if (input.empty()) return result;

        glm::vec3 minimum = input[0].pos;
        glm::vec3 maximum = input[0].pos;

        for (const Particle& p : input) {
            minimum = glm::min(minimum, p.pos);
            maximum = glm::max(maximum, p.pos);
        }

        std::vector<Mcode> sorted;
        sorted.reserve(input.size());

        for (uint32_t i = 0; i < input.size(); ++i) {
            sorted.push_back({ encodeMorton(input[i].pos, minimum, maximum), i });
        }

        std::sort(sorted.begin(), sorted.end(), [](const Mcode& a, const Mcode& b) {
            if (a.code != b.code) return a.code < b.code;
            return a.pId < b.pId;
            });

        result.particles.reserve(input.size());
        result.mcodes.reserve(input.size());

        for (size_t i = 0; i < sorted.size();) {
            size_t start = i;
            uint64_t code = sorted[i].code;

            glm::dvec3 momentum(0.0);
            glm::dvec3 weightedPosition(0.0);
            double mass = 0.0;
            double totalEnergy = 0.0;

            while (i < sorted.size() && sorted[i].code == code) {
                const Particle& p = input[sorted[i].pId];

                glm::dvec3 position = p.pos;
                glm::dvec3 velocity = p.vel;
                double m = p.mass;

                weightedPosition += position * m;
                momentum += velocity * m;
                totalEnergy += p.E + 0.5 * m * glm::dot(velocity, velocity);
                mass += m;

                ++i;
            }

            if (mass <= 0.0) continue;

            glm::dvec3 mergedPosition = weightedPosition / mass;
            glm::dvec3 mergedVelocity = momentum / mass;
            double mergedEnergy = totalEnergy - 0.5 * mass * glm::dot(mergedVelocity, mergedVelocity);

            Particle merged = input[sorted[start].pId];

            merged.pos = glm::vec3(mergedPosition);
            merged.mass = static_cast<float>(mass);
            merged.vel = glm::vec3(mergedVelocity);
            merged.E = static_cast<float>(mergedEnergy);
            merged.acc = glm::vec3(0.0f);
            merged.oId = -1.0f;

            uint32_t destination = static_cast<uint32_t>(result.particles.size());

            result.particles.push_back(merged);
            result.mcodes.push_back({ code, destination });
        }

        return result;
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
