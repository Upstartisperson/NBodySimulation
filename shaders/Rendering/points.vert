#version 460 core

#define USE_PARTICLE_INPUT

#include "../Common/common.glsl"
#include "../Common/buffers.glsl"

uniform mat4 view;
uniform mat4 projection;
uniform float focalLengthPixels;
uniform float massConst;
layout(binding = 0) uniform sampler2D stellarLut;
// Minimum log mass, inverse log mass span, energy pivot, inverse log energy span.
uniform vec4 stellarLutDomain;

flat out vec4 vertexColor;

void main() {
	Particle particle = pbuffI[gl_VertexID];
	vec4 viewPosition = view * vec4(particle.mPos.xyz, 1.0);
	float depth = -viewPosition.z;
	float radius = massConst * pow(max(particle.mPos.w, 0.0), 0.8);

	if (depth <= 0.0 || radius <= 0.0) {
		// Clip invisible points while keeping the programmed point size positive.
		gl_Position = vec4(0.0, 0.0, 2.0, 1.0);
		gl_PointSize = 1.0;
		vertexColor = vec4(0.0);
		return;
	}

	float massCoord = (log(particle.mPos.w) - stellarLutDomain.x) * stellarLutDomain.y;
	float energy = max(particle.eVel.w, 0.0);
	float energyCoord = log(1.0 + energy / stellarLutDomain.z) * stellarLutDomain.w;
	vec2 coord = clamp(vec2(massCoord, energyCoord), 0.0, 1.0);
	vec2 lutSize = vec2(textureSize(stellarLut, 0));
	vec2 uv = (coord * (lutSize - 1.0) + 0.5) / lutSize;
	float dia = 2.0 * radius * focalLengthPixels / depth;
	vertexColor = vec4(textureLod(stellarLut, uv, 0.0).rgb, 1.0) / (depth * depth) * ((dia < 0.00001) ? dia * dia * 10000000000.0 : 1.0);

	// TODO: Update to give a boundry this boundy will be used to calculate the subpixel displacements
	gl_Position = projection * viewPosition;
	gl_PointSize = clamp(dia, 1.0, 100.0);
}
