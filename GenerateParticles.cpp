//#include "utils.h"
//#include <algorithm>
//#include <cstdint>
//#include <random>
//#include <vector>
//#include <glm/glm.hpp>
//
//
//using vec3 = glm::vec3;
//
//class GenerateParticles {
//
//public:
//    std::random_device rd;
//    const uint32_t seed;
//    std::mt19937 gen;
//    std::uniform_int_distribution<int> dirDist;
//    std::uniform_real_distribution<float> uDist;
//    std::normal_distribution<float> nDist;
//    std::lognormal_distribution<float> lnDist;
//
//    const float s = 0.57f;
//    // Choose the log-space mean so the unclamped distribution has mean 1.0.
//    // For a lognormal distribution, E[X] = exp(m + s^2 / 2).
//    const float m = -(s * s) / 2.0f;
//
//
//public:
//    GenerateParticles(uint32_t s) : seed(s), gen(seed), dirDist(0, 1), uDist(-1.0f, 1.0f), nDist(0.0f, 0.33f), lnDist(m, s) {}
//
//    float sampleLogNormal() {
//        return std::clamp(lnDist(gen), 0.1f, 100.0f);
//    }
//
//    float sampleNormal() {
//        return std::clamp(nDist(gen), -1.0f, 1.0f);
//    }
//
//    std::vector<Particle> genGalaxy(int gnum, int pnum, float mass, float range, float gravConstant) {
//        std::vector<Particle> pvec;
//        pvec.reserve(pnum);
//
//        int gChildren = (pnum - gnum) / gnum;
//        int childRemainder = pnum - gChildren * gnum + gnum;
//        int dir = dirDist(gen) ? 1 : -1;
//
//
//        for (int i = 0; i < gnum; i++) {
//
//            Particle p{};
//            p.pos = vec3(uDist(gen), uDist(gen), uDist(gen)) * range;
//            p.mass = mass;// *sampleLogNormal();
//
//
//            float len = glm::length(p.pos);
//            float v = sqrt(gravConstant * mass * (gnum - 1) / len);
//
//
//            p.vel = v * glm::cross(static_cast<float>(dir) * vec3(0, 0, 1), p.pos) / len;
//            p.vel *= 1.0f + (1e-1f) * vec3(nDist(gen), nDist(gen), nDist(gen));
//
//            vec3 normal = glm::normalize(vec3(uDist(gen), uDist(gen), uDist(gen)));
//
//            p.E = 0;
//            p.acc = vec3(0.0f);
//            p.oId = -1.0f;
//            pvec.push_back(p);
//            genCluster((i) ? gChildren: childRemainder + gChildren, p.mass * 1e-5, p.mass, range * 1e-10, normal, p.pos, p.vel, pvec, gravConstant);
//        }
//
//        return pvec;
//    }
//
//
//    void genCluster(int num, float mass, float gMass, float range, vec3 normal, vec3 com, vec3 gVel, std::vector<Particle>& pvec, float gravConstant) {
//        int dir = dirDist(gen) ? 1 : -1;
//
//        for (int i = 0; i < num; i++) {
//            float dist = (nDist(gen) + 1.1f) * range / 2.0f;
//
//            Particle p{};
//            p.pos = vec3(uDist(gen), uDist(gen), uDist(gen)) * dist; //might need addinal normalization
//            p.pos /= (0.9f) * dist * normal;
//            p.pos += com;
//
//            p.mass = mass;// * sampleLogNormal();
//            float len = glm::length(p.pos - com);
//            float v = sqrt(gravConstant * gMass / len);
//            p.vel = v * glm::cross(static_cast<float>(dir) * normal, p.pos - com) / len;
//            p.vel *= 1.0f + (1e-1f) * vec3(nDist(gen), nDist(gen), nDist(gen));
//            p.vel += gVel;
//
//            p.E = 0;
//            p.acc = vec3(0.0f);
//            p.oId = -1.0f;
//            pvec.push_back(p);
//        }
//    }
//
//};
//
//
//
#include "utils.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numbers>
#include <random>
#include <stdexcept>
#include <vector>

class GenerateParticles {
public:
    const std::uint32_t seed;
    std::mt19937 gen;
    std::uniform_int_distribution<int> dirDist;
    std::uniform_int_distribution<int> armDist;
    std::uniform_real_distribution<float> uDist;
    std::normal_distribution<float> nDist;
    std::lognormal_distribution<float> lnDist;

    explicit GenerateParticles(std::uint32_t randomSeed)
        : seed(randomSeed), gen(randomSeed), dirDist(0, 1), uDist(-1.0f, 1.0f),
          nDist(0.0f, 0.33f), lnDist(LogMassMean, LogMassStdDev), armDist(1, 10) {}

    float sampleLogNormal() {
        return std::clamp(lnDist(gen), 0.1f, 100.0f);
    }

    float sampleNormal() {
        return std::clamp(nDist(gen), -1.0f, 1.0f);
    }

    std::vector<Particle> genGalaxyCluster(int gnum, int pnum, float mass, float grange, float prange, float gravConstant) {
        if (gnum == 0 && pnum == 0) return {};
        if (gnum <= 0 || pnum < gnum) {
            throw std::invalid_argument("Galaxy count must be positive and at most the total particle count.");
        }
        validateParameters(mass, grange, gravConstant);

		grange;

        std::vector<Particle> particles;
        particles.reserve(pnum);
        
        const int totalChildren = pnum - gnum;
        const int bhChildren = 1.5f * totalChildren / gnum;
        const int childrenPerGalaxy = (totalChildren - bhChildren) / gnum;
        const int extraChildren = (totalChildren - bhChildren) % gnum;
        const float direction = dirDist(gen) ? 1.0f : -1.0f;
        const glm::vec3 axis(0.0f, 0.0f, direction);
        const float bhmass = mass * 1e2;
        const double gravityMass = static_cast<double>(gravConstant) * bhmass + static_cast<double>(gravConstant) * mass * (gnum - 2);

        particles.push_back({ glm::vec3(0.0f), bhmass, glm::vec3(0.0f), 0.0f, glm::vec3(0.0f), -1.0f});

        const glm::vec3 reference = std::abs(axis.z) < 0.9f
            ? glm::vec3(0.0f, 0.0f, 1.0f)
            : glm::vec3(0.0f, 1.0f, 0.0f);
        const glm::vec3 planeX = glm::normalize(glm::cross(reference, axis));
        const glm::vec3 planeY = glm::cross(axis, planeX);

        if (childrenPerGalaxy > 0) {
            genCluster(bhChildren, bhmass * 1e-7, bhmass, prange * 2,
                glm::vec3(0,0,1), glm::vec3(0.0f), glm::vec3(0.0f), particles, gravConstant);
        }

        for (int i = 1; i < gnum; ++i) {
            const float radiusFraction = std::clamp((sampleNormal() + 1.1f) * 0.5f, 0.0f, 1.0f);
            const float radius = radiusFraction * grange +  2* prange;
            const float angle = std::numbers::pi_v<float> *uDist(gen);
            const glm::vec3 offset = radius * (std::cos(angle) * planeX + std::sin(angle) * planeY + float(0.8f) * nDist(gen) * axis);

            const float particleMass = mass * sampleLogNormal();
            const glm::vec3 velocity =  circularVelocity(offset, direction * axis, gravityMass);
            particles.push_back({ offset, particleMass, velocity, 0.0f, glm::vec3(0.0f), -1.0f });

            const int childCount = childrenPerGalaxy + (i < extraChildren ? 1 : 0);
            if (childCount > 0) {
                glm::vec3 normal = glm::vec3(0, 0, 10) + randomVector();
                genCluster(childCount, particleMass * 1e-7, particleMass, grange,
                    normal, offset, velocity, particles, gravConstant);
            }
        }

        return particles;
    }

    std::vector<Particle> genGalaxy(int gnum, int pnum, float mass, float grange, float prange, float gravConstant) {
        if (gnum == 0 && pnum == 0) return {};
        if (gnum <= 0 || pnum < gnum) {
            throw std::invalid_argument("Galaxy count must be positive and at most the total particle count.");
        }
        validateParameters(mass, grange, gravConstant);

        std::vector<Particle> particles;
        particles.reserve(pnum);
        const int totalChildren = pnum - gnum;
        const int childrenPerGalaxy = totalChildren / gnum;
        const int extraChildren = totalChildren % gnum;
        const float direction = dirDist(gen) ? 1.0f : -1.0f;
        const glm::vec3 axis(0.0f, 0.0f, direction);
        const double gravityMass = static_cast<double>(gravConstant) * mass * (gnum - 1);

        for (int i = 0; i < gnum; ++i) {
            const glm::vec3 position = randomVector() * grange;
            const float particleMass = mass * sampleLogNormal();
            const glm::vec3 velocity = circularVelocity(position, axis, gravityMass);
            particles.push_back({position, particleMass, velocity, 0.0f, glm::vec3(0.0f), -1.0f});

            const int childCount = childrenPerGalaxy + (i < extraChildren ? 1 : 0);
            if (childCount > 0) {
                genCluster(childCount, particleMass * 1e-7, particleMass, prange,
                           randomVector(), position, velocity, particles, gravConstant);
            }
        }

        return particles;
    }

    void genCluster(int num, float mass, float gMass, float range, glm::vec3 normal,
                    glm::vec3 com, glm::vec3 gVel, std::vector<Particle>& particles, float gravConstant) {
        if (num < 0) throw std::invalid_argument("Cluster particle count must be nonnegative.");
        if (num == 0) return;
        validateParameters(mass, range, gravConstant);
        if (!std::isfinite(gMass) || gMass < 0.0f || !isFinite(normal) || !isFinite(com) || !isFinite(gVel)) {
            throw std::invalid_argument("Cluster mass must be nonnegative and its vectors must be finite.");
        }

        if (normal == glm::vec3(0.0f)) normal = glm::vec3(0.0f, 0.0f, 1.0f);
        const glm::vec3 axis(glm::normalize(glm::dvec3(normal)));
        const glm::vec3 reference = std::abs(axis.z) < 0.9f
            ? glm::vec3(0.0f, 0.0f, 1.0f)
            : glm::vec3(0.0f, 1.0f, 0.0f);
        const glm::vec3 planeX = glm::normalize(glm::cross(reference, axis));
        const glm::vec3 planeY = glm::cross(axis, planeX);
        const float direction = dirDist(gen) ? 1.0f : -1.0f;
        const double gravityMass = static_cast<double>(gravConstant) * gMass;

        for (int i = 0; i < num; ++i) {
            //const float direction = dirDist(gen) ? 1.0f : -1.0f;
            const float radiusFraction = std::clamp((sampleNormal() + 1.1f) * 0.5f, 0.0f, 1.0f);
            const float radius = radiusFraction * range;
            const float angle = std::numbers::pi_v<float> *uDist(gen);// / (10) + 3.14159 / 5 * armDist(gen); //added armDist
            const glm::vec3 offset = radius * (std::cos(angle) * planeX + std::sin(angle) * planeY + float(1e-1) * nDist(gen) * axis);

            const float particleMass = mass * sampleLogNormal();
            const glm::vec3 velocity = gVel + circularVelocity(offset, direction * axis, gravityMass);
            particles.push_back({com + offset, particleMass, velocity, 0.0f, glm::vec3(0.0f), -1.0f});
        }
    }

private:
    static constexpr float LogMassMean = 1.0f;
    static constexpr float LogMassStdDev = 0.57f;

    static bool isFinite(const glm::vec3& value) {
        return std::isfinite(value.x) && std::isfinite(value.y) && std::isfinite(value.z);
    }

    static void validateParameters(float mass, float range, float gravConstant) {
        if (!std::isfinite(mass) || mass <= 0.0f || !std::isfinite(range) || range < 0.0f ||
            !std::isfinite(gravConstant) || gravConstant < 0.0f) {
            throw std::invalid_argument("Mass must be positive, and range and gravity must be nonnegative finite values.");
        }
    }

    glm::vec3 randomVector() {
        const float x = uDist(gen);
        const float y = uDist(gen);
        const float z = uDist(gen);
        return glm::vec3(x, y, z);
    }

    glm::vec3 circularVelocity(const glm::vec3& offset, const glm::vec3& axis, double gravityMass) {
        const glm::dvec3 displacement(offset);
        const glm::dvec3 tangent = glm::cross(glm::dvec3(axis), displacement);
        const double tangentLength = glm::length(tangent);
        if (tangentLength == 0.0) return glm::vec3(0.0f);

        const double speed = std::sqrt(gravityMass / glm::length(displacement));
        const double speedVariation = 1.0 + 0.1 * sampleNormal();
        return glm::vec3(tangent * (speed * speedVariation / tangentLength)) + 0.1f * ((float)speed * randomVector());
    }
};
