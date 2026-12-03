// #version 330 core

// layout (location = 0) in vec3 aPos;
// layout (location = 1) in vec3 aColor;     // RGB star color (e.g., blackbody temperature)
// layout (location = 2) in float aRadius;   // Physical or visual star size in world units

// uniform mat4 view;
// uniform mat4 projection;
// uniform vec2 uViewportSize; // Window width & height in pixels

// out vec2 vCenterPx;
// out float vRadiusPx;
// out vec3 vColor;

// void main() {
//     vec4 viewPos = view * vec4(aPos, 1.0);
//     gl_Position = projection * viewPos;

//     // Perspective projection scale: projection[1][1] == 1.0 / tan(fov / 2.0)
//     float pxPerWorldUnit = (uViewportSize.y * 0.5) * projection[1][1] / max(-viewPos.z, 0.0001);
//     float trueRadiusPx = aRadius * pxPerWorldUnit;

//     // Clamp minimum visual radius to 0.85 px so sub-pixel stars span ~2x2 pixels smoothly
//     float minRadiusPx = 0.85;
//     vRadiusPx = max(trueRadiusPx, minRadiusPx);

//     // Conserve light energy: shrink brightness by area ratio when radius is clamped
//     float areaRatio = (trueRadiusPx * trueRadiusPx) / (vRadiusPx * vRadiusPx);
//     vColor = aColor * clamp(areaRatio, 0.0, 1.0);

//     // Pad bounding square for sub-pixel shift (+1 px) and soft halo falloff (2.5x radius)
//     float haloRadiusPx = vRadiusPx * 2.5;
//     gl_PointSize = ceil(haloRadiusPx * 2.0) + 2.0;

//     // Exact sub-pixel screen center [0, uViewportSize]
//     vec2 ndc = gl_Position.xy / gl_Position.w;
//     vCenterPx = (ndc * 0.5 + 0.5) * uViewportSize;
// }

#version 430 core
#extension GL_ARB_gpu_shader_int64 : require
layout (location = 0) in vec2 position;

void main() {
	gl_Position = vec4(position, 0.0, 1.0);
	gl_PointSize = 10.0;
	uint64_t a;// = uint64_t(1u);
	// uint64_t b = 1;
	// uint64_t c = a + b;
}