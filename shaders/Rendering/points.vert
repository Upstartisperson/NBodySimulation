#version 460 core

#define USE_PARTICLE_INPUT

#include "../Common/common.glsl"
#include "../Common/buffers.glsl"


flat out vec4 vertexColor;

void main() {
	Particle particle = pbuffI[gl_VertexID];
	gl_Position = vec4(particle.mPos.xyz, 1.0);
	gl_PointSize = 20.0;
	vertexColor = vec4(1.0, 1.0, 1.0, 1.0);//particleColors[gl_VertexID];
}
