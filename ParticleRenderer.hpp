#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <optional>
#include <stdexcept>
#include <vector>

#include "ShaderMethods.hpp"
#include "utils.h"
#include <glm/gtc/constants.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

class ParticleRenderer {
public:
    ParticleRenderer(GLFWwindow* window, GLuint particleCountBuffer, float massConst = 0.003f)
        : window(window), particleCountBuffer(particleCountBuffer) {
        const double logMassMin = std::log(MinLutMass);
        const double logMassSpan = std::log(MaxLutMass / MinLutMass);
        const double logEnergySpan = std::log1p(MaxLutEnergy / EnergyLogPivot);
        const auto texels = buildStellarLut(logMassMin, logMassSpan, logEnergySpan);

        program = createGraphicsProgram("shaders/Rendering/points.vert", "shaders/Rendering/points.frag");
        try {
            bloomProgram = createProgram(GL_COMPUTE_SHADER, "shaders/Rendering/bloom.comp");
            toneMapProgram = createGraphicsProgram("shaders/Rendering/fullscreen.vert",
                                                   "shaders/Rendering/tone_map.frag");
        } catch (...) {
            glDeleteProgram(bloomProgram);
            glDeleteProgram(program);
            throw;
        }
        bloomDirectionLocation = glGetUniformLocation(bloomProgram, "blurDirection");
        glProgramUniform1f(bloomProgram, glGetUniformLocation(bloomProgram, "exposure"), Exposure);
        glProgramUniform1f(bloomProgram, glGetUniformLocation(bloomProgram, "bloomThreshold"), BloomThreshold);
        glProgramUniform1i(bloomProgram, glGetUniformLocation(bloomProgram, "downsampleFactor"), BloomDownsampleFactor);
        glProgramUniform1f(toneMapProgram, glGetUniformLocation(toneMapProgram, "exposure"), Exposure);
        glProgramUniform1f(toneMapProgram, glGetUniformLocation(toneMapProgram, "bloomStrength"), BloomStrength);
        glProgramUniform1f(toneMapProgram, glGetUniformLocation(toneMapProgram, "bloomDownsampleFactor"),
                           static_cast<float>(BloomDownsampleFactor));

        glGenVertexArrays(1, &vertexArray);
        viewLocation = glGetUniformLocation(program, "view");
        projectionLocation = glGetUniformLocation(program, "projection");
        focalLengthLocation = glGetUniformLocation(program, "focalLengthPixels");
        glProgramUniform1f(program, glGetUniformLocation(program, "massConst"), massConst);
        glProgramUniform4f(program, glGetUniformLocation(program, "stellarLutDomain"),
                           static_cast<float>(logMassMin), static_cast<float>(1.0 / logMassSpan),
                           static_cast<float>(EnergyLogPivot), static_cast<float>(1.0 / logEnergySpan));

        glCreateTextures(GL_TEXTURE_2D, 1, &stellarLut);
        glTextureStorage2D(stellarLut, 1, GL_RGBA32F, LutWidth, LutHeight);
        glTextureSubImage2D(stellarLut, 0, 0, 0, LutWidth, LutHeight, GL_RGBA, GL_FLOAT, texels.data());
        glTextureParameteri(stellarLut, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTextureParameteri(stellarLut, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTextureParameteri(stellarLut, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(stellarLut, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

        glfwSetWindowUserPointer(window, this);
        glfwSetScrollCallback(window, [](GLFWwindow* scrolledWindow, double, double yOffset) {
            auto* renderer = static_cast<ParticleRenderer*>(glfwGetWindowUserPointer(scrolledWindow));
            renderer->dolly(yOffset);
        });
        glfwSetMouseButtonCallback(window, [](GLFWwindow* inputWindow, int button, int action, int) {
            if (button != GLFW_MOUSE_BUTTON_LEFT) return;

            auto* renderer = static_cast<ParticleRenderer*>(glfwGetWindowUserPointer(inputWindow));
            renderer->orbitDragging = action == GLFW_PRESS;
            renderer->orbitCursor.reset();
        });
        glfwSetCursorPosCallback(window, [](GLFWwindow* inputWindow, double x, double y) {
            auto* renderer = static_cast<ParticleRenderer*>(glfwGetWindowUserPointer(inputWindow));
            if (renderer->orbitDragging) renderer->orbitTo(glm::dvec2(x, y));
        });
    }

    ~ParticleRenderer() {
        glfwSetCursorPosCallback(window, nullptr);
        glfwSetMouseButtonCallback(window, nullptr);
        glfwSetScrollCallback(window, nullptr);
        glfwSetWindowUserPointer(window, nullptr);
        deleteRenderTargets();
        glDeleteProgram(toneMapProgram);
        glDeleteProgram(bloomProgram);
        glDeleteTextures(1, &stellarLut);
        glDeleteVertexArrays(1, &vertexArray);
        glDeleteProgram(program);
    }

    ParticleRenderer(const ParticleRenderer&) = delete;
    ParticleRenderer& operator=(const ParticleRenderer&) = delete;

    // Mass is in solar-mass units and energy is the simulation's excess internal energy.
    // RGB is linear emission and W is the exponential cooling coefficient per simulation time unit.
    static glm::vec4 calculateStellarEmission(double mass, double energy) {
        constexpr double SolarTemperature = 5772.0;
        constexpr double HeatLuminosityPerEnergy = 1000.0;
        constexpr double CoolingHalfEnergy = 0.01;
        constexpr double BaseCoolingRate = 2.0;
        constexpr double HotCoolingRate = 10.0;
        constexpr double SolarEmission = 0.25;
        constexpr double SolarMass = 1;


        mass = std::clamp(mass, MinLutMass, MaxLutMass);
        energy = std::clamp(energy, 0.0, MaxLutEnergy);

        const double relativeArea = std::pow(mass, 1.6); // Area scales as the square of M^0.8.
        const double quietTemperatureRatio = std::pow(mass, 0.35); //0.35
        const double temperatureRatioFourth = std::pow(quietTemperatureRatio, 4.0)
                                             + HeatLuminosityPerEnergy * energy / relativeArea;
        //const double temperature = SolarTemperature * std::pow(temperatureRatioFourth, 0.8); //0.25
        const double temperature = 4000 * std::pow(mass / SolarMass, 0.5); //0.25
        const double luminosity = relativeArea * temperatureRatioFourth * 1e13; // In solar luminosities.

        // Planck's spectrum weighted by the visible matching functions. Divide out T^4 to
        // get visible XYZ per unit bolometric power, then scale by the star's luminosity.
        static const double solarY = blackbodyXyz(SolarTemperature).y;
        const glm::dvec3 xyz = blackbodyXyz(temperature) *
            (SolarEmission * luminosity / (temperatureRatioFourth * solarY));
        const glm::dvec3 rgb(
            3.24097 * xyz.x - 1.53738 * xyz.y - 0.49861 * xyz.z,
           -0.96924 * xyz.x + 1.87597 * xyz.y + 0.04156 * xyz.z,
            0.05563 * xyz.x - 0.20398 * xyz.y + 1.05697 * xyz.z);
        const double decayRate = BaseCoolingRate + (HotCoolingRate - BaseCoolingRate)
                               * energy / (energy + CoolingHalfEnergy);
        return glm::vec4(glm::vec3(rgb), static_cast<float>(decayRate));
    }

    void draw() {
        int width = 0;
        int height = 0;
        glfwGetFramebufferSize(window, &width, &height);
        if (width == 0 || height == 0) return;

        resizeRenderTargets(width, height);
        glBindFramebuffer(GL_FRAMEBUFFER, sceneFramebuffer);
        glViewport(0, 0, width, height);
        // Match the dark blue background after exposure and sRGB encoding.
        const GLfloat background[] = {0.00155f / Exposure, 0.00155f / Exposure, 0.0031f / Exposure, 1.0f};
        glClearNamedFramebufferfv(sceneFramebuffer, GL_COLOR, 0, background);
        glClear(GL_DEPTH_BUFFER_BIT);

        SimInfo scene{};
        glMemoryBarrier(GL_BUFFER_UPDATE_BARRIER_BIT);
        glGetNamedBufferSubData(particleCountBuffer, 0, sizeof(scene), &scene);
        if (scene.pnum != 0) drawParticles(scene, width, height);

        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        presentScene();
    }

private:
    // Exposure is tuned to the generated galaxy's stellar luminosity range.
    static constexpr float Exposure = 0.00001f;
    static constexpr float BloomThreshold = 1.0f; // In exposed linear luminance.
    static constexpr float BloomStrength = 0.02f;
    static constexpr int BloomDownsampleFactor = 4;
    static constexpr int PostProcessGroupSize = 8;

    void drawParticles(const SimInfo& scene, int width, int height) {
        const glm::vec3 maxExtent = glm::max(glm::abs(glm::vec3(scene.bounds[0])),
                                             glm::abs(glm::vec3(scene.bounds[1])));
        const float paddedRadius = 1.1f * std::max(0.05f, glm::length(maxExtent));
        const float aspect = static_cast<float>(width) / static_cast<float>(height);
        const float verticalFov = glm::radians(45.0f);
        if (initialCameraDistance == 0.0f) {
            // Fit an origin-centered sphere inside the narrower field of view.
            const float halfFov = std::atan(std::tan(verticalFov * 0.5f) * std::min(1.0f, aspect));
            initialCameraDistance = std::max(2.5f, paddedRadius / std::sin(halfFov));
        }
        const float cameraDistance = static_cast<float>(initialCameraDistance * zoomFactor);

        const double horizontal = std::cos(orbitPitch);
        const glm::vec3 cameraPosition = cameraDistance * glm::vec3(
            horizontal * std::sin(orbitYaw), std::sin(orbitPitch), horizontal * std::cos(orbitYaw));
        const glm::mat4 view = glm::lookAtRH(cameraPosition,
                                            glm::vec3(0.0f), glm::vec3(0.0f, 1.0f, 0.0f));
        const float clipRadius = std::max(paddedRadius, 0.001f * cameraDistance);
        const float nearPlane = std::max(0.001f * cameraDistance, cameraDistance - clipRadius);
        const float farPlane = cameraDistance + clipRadius;
        const glm::mat4 projection = glm::perspectiveRH_NO(verticalFov, aspect, nearPlane, farPlane);
        // The projection's vertical scale converts to pixels using half the framebuffer height.
        const float focalLengthPixels = 0.5f * static_cast<float>(height) * projection[1][1];

        glUseProgram(program);
        glUniformMatrix4fv(viewLocation, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(projectionLocation, 1, GL_FALSE, glm::value_ptr(projection));
        glUniform1f(focalLengthLocation, focalLengthPixels);
        glBindTextureUnit(0, stellarLut);
        glBindVertexArray(vertexArray);
        glEnable(GL_PROGRAM_POINT_SIZE);
        glEnable(GL_DEPTH_TEST);
        // OctBuilder leaves the current compacted particle buffer bound to SSBO_PARTICLE_INPUT.
        glDrawArrays(GL_POINTS, 0, static_cast<GLsizei>(scene.pnum));
    }

    static GLuint createRenderTexture(GLenum format, int width, int height, GLint filter) {
        GLuint texture = 0;
        glCreateTextures(GL_TEXTURE_2D, 1, &texture);
        glTextureStorage2D(texture, 1, format, width, height);
        glTextureParameteri(texture, GL_TEXTURE_MIN_FILTER, filter);
        glTextureParameteri(texture, GL_TEXTURE_MAG_FILTER, filter);
        glTextureParameteri(texture, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTextureParameteri(texture, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        return texture;
    }

    void deleteRenderTargets() {
        glDeleteFramebuffers(1, &sceneFramebuffer);
        glDeleteRenderbuffers(1, &sceneDepth);
        glDeleteTextures(1, &sceneColor);
        glDeleteTextures(static_cast<GLsizei>(bloomTextures.size()), bloomTextures.data());
    }

    void resizeRenderTargets(int width, int height) {
        if (width == renderWidth && height == renderHeight) return;
        deleteRenderTargets();
        renderWidth = renderHeight = 0;

        // The stellar LUT can emit values above the range of half-float color.
        sceneColor = createRenderTexture(GL_RGBA32F, width, height, GL_NEAREST);
        glCreateRenderbuffers(1, &sceneDepth);
        glNamedRenderbufferStorage(sceneDepth, GL_DEPTH_COMPONENT24, width, height);
        glCreateFramebuffers(1, &sceneFramebuffer);
        glNamedFramebufferTexture(sceneFramebuffer, GL_COLOR_ATTACHMENT0, sceneColor, 0);
        glNamedFramebufferRenderbuffer(sceneFramebuffer, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, sceneDepth);

        bloomWidth = (width + BloomDownsampleFactor - 1) / BloomDownsampleFactor;
        bloomHeight = (height + BloomDownsampleFactor - 1) / BloomDownsampleFactor;
        for (GLuint& texture : bloomTextures) {
            texture = createRenderTexture(GL_RGBA32F, bloomWidth, bloomHeight, GL_LINEAR);
        }

        if (glCheckNamedFramebufferStatus(sceneFramebuffer, GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
            throw std::runtime_error("Could not create the HDR render targets.");
        }
        renderWidth = width;
        renderHeight = height;
    }

    static void dispatchPostProcess(int width, int height) {
        glDispatchCompute((width + PostProcessGroupSize - 1) / PostProcessGroupSize,
                          (height + PostProcessGroupSize - 1) / PostProcessGroupSize, 1);
    }

    void runBloomPass(GLuint source, GLuint destination, int directionX, int directionY) {
        glBindTextureUnit(0, source);
        glBindImageTexture(0, destination, 0, GL_FALSE, 0, GL_WRITE_ONLY, GL_RGBA32F);
        glProgramUniform2i(bloomProgram, bloomDirectionLocation, directionX, directionY);
        dispatchPostProcess(bloomWidth, bloomHeight);
        // The next pass reads this image as a texture and can reuse the previous source for output.
        glMemoryBarrier(GL_TEXTURE_FETCH_BARRIER_BIT | GL_SHADER_IMAGE_ACCESS_BARRIER_BIT);
    }

    void presentScene() {
        glUseProgram(bloomProgram);
        runBloomPass(sceneColor, bloomTextures[0], 0, 0);
        runBloomPass(bloomTextures[0], bloomTextures[1], 1, 0);
        runBloomPass(bloomTextures[1], bloomTextures[0], 0, 1);

        glUseProgram(toneMapProgram);
        glBindTextureUnit(0, sceneColor);
        glBindTextureUnit(1, bloomTextures[0]);
        glDisable(GL_DEPTH_TEST);
        // The tone mapper encodes sRGB in the shader.
        glDisable(GL_FRAMEBUFFER_SRGB);
        glBindVertexArray(vertexArray);
        glDrawArrays(GL_TRIANGLES, 0, 3);
    }

    static constexpr int LutWidth = 128;
    static constexpr int LutHeight = 128;
    static constexpr double MinLutMass = 0.01;
    static constexpr double MaxLutMass = 1024.0;
    static constexpr double EnergyLogPivot = 0.001;
    static constexpr double MaxLutEnergy = 100.0;

    static glm::dvec3 blackbodyXyz(double temperature) {
        struct SpectralSample {
            double planckExponentScale;
            glm::dvec3 xyzWeight;
        };

        static const auto samples = [] {
            std::array<SpectralSample, 80> result{};
            for (std::size_t i = 0; i < result.size(); ++i) {
                const double wavelength = 382.5 + 5.0 * static_cast<double>(i); // Midpoints in 380–780 nm.
                const auto gaussian = [wavelength](double center, double left, double right) {
                    const double offset = (wavelength - center) * (wavelength < center ? left : right);
                    return std::exp(-0.5 * offset * offset);
                };

                // Wyman, Sloan and Shirley's CIE 1931 XYZ fit.
                // https://jcgt.org/published/0002/02/01/
                const glm::dvec3 xyz(
                    0.362 * gaussian(442.0, 0.0624, 0.0374) + 1.056 * gaussian(599.8, 0.0264, 0.0323)
                        - 0.065 * gaussian(501.1, 0.0490, 0.0382),
                    0.821 * gaussian(568.8, 0.0213, 0.0247) + 0.286 * gaussian(530.9, 0.0613, 0.0322),
                    1.217 * gaussian(437.0, 0.0845, 0.0278) + 0.681 * gaussian(459.0, 0.0385, 0.0725));
                // Constant factors cancel when normalized against the solar spectrum.
                result[i] = { 1.438776877e7 / wavelength, xyz * std::pow(560.0 / wavelength, 5.0) };
            }
            return result;
        }();

        glm::dvec3 xyz(0.0);
        for (const auto& sample : samples) {
            xyz += sample.xyzWeight / std::expm1(sample.planckExponentScale / temperature);
        }
        return xyz;
    }

    static std::vector<glm::vec4> buildStellarLut(double logMassMin, double logMassSpan, double logEnergySpan) {
        static_assert(sizeof(glm::vec4) == 4 * sizeof(float));
        std::vector<glm::vec4> texels(LutWidth * LutHeight);
        for (int y = 0; y < LutHeight; ++y) {
            const double v = static_cast<double>(y) / (LutHeight - 1);
            const double energy = EnergyLogPivot * std::expm1(v * logEnergySpan);
            for (int x = 0; x < LutWidth; ++x) {
                const double u = static_cast<double>(x) / (LutWidth - 1);
                const double mass = std::exp(logMassMin + u * logMassSpan);
                texels[y * LutWidth + x] = calculateStellarEmission(mass, energy);
            }
        }
        return texels;
    }

    void orbitTo(const glm::dvec2& cursor) {
        constexpr double RadiansPerPixel = 0.005;
        const double pitchLimit = glm::radians(89.0);
        // Use the first cursor event of each drag as the baseline.
        if (!orbitCursor) {
            orbitCursor = cursor;
            return;
        }

        const glm::dvec2 delta = cursor - *orbitCursor;
        orbitCursor = cursor;
        orbitYaw = std::remainder(orbitYaw - delta.x * RadiansPerPixel, glm::two_pi<double>());
        // Stop short of the poles to keep the view's up direction defined.
        orbitPitch = std::clamp(orbitPitch + delta.y * RadiansPerPixel, -pitchLimit, pitchLimit);
    }

    void dolly(double yOffset) {
        const double referenceDistance = std::max(2.5f, initialCameraDistance);
        const double maxZoom = std::max(1.0, 1e9 / referenceDistance);
        zoomFactor = std::clamp(zoomFactor * std::pow(0.85, yOffset), 0.1 / referenceDistance, maxZoom);
    }

    GLFWwindow* window;
    GLuint particleCountBuffer;
    GLuint program = 0;
    GLuint bloomProgram = 0;
    GLuint toneMapProgram = 0;
    GLuint sceneFramebuffer = 0;
    GLuint sceneColor = 0;
    GLuint sceneDepth = 0;
    std::array<GLuint, 2> bloomTextures{};
    int renderWidth = 0;
    int renderHeight = 0;
    int bloomWidth = 0;
    int bloomHeight = 0;
    GLuint stellarLut = 0;
    GLuint vertexArray = 0;
    GLint bloomDirectionLocation = -1;
    GLint viewLocation = -1;
    GLint projectionLocation = -1;
    GLint focalLengthLocation = -1;
    float initialCameraDistance = 0.0f;
    double zoomFactor = 1.0;
    double orbitYaw = 0.0;
    double orbitPitch = 0.0;
    std::optional<glm::dvec2> orbitCursor;
    bool orbitDragging = false;
};
