// #version 330 core

// in vec2 vCenterPx;
// in float vRadiusPx;
// in vec3 vColor;

// out vec4 FragColor;

// void main() {
//     vec2 offset = gl_FragCoord.xy - vCenterPx;
//     float distSq = dot(offset, offset);

//     // Normalize squared distance relative to the star's core radius²
//     float normDistSq = distSq / (vRadiusPx * vRadiusPx);

//     // Cut off beyond 2.5x radius (2.5² = 6.25) to match gl_PointSize bounds cleanly
//     if (normDistSq > 6.25) {
//         discard;
//     }

//     // Smooth Gaussian core + subtle outer halo (zero sqrt calls)
//     float core = exp(-normDistSq * 2.2);
//     float halo = exp(-normDistSq * 0.6) * 0.25;

//     // Fade smoothly to 0 right at the 6.25 cutoff so there is no hard square border
//     float edgeFade = 1.0 - smoothstep(4.0, 6.25, normDistSq);
//     float intensity = (core + halo) * edgeFade;

//     FragColor = vec4(vColor * intensity, 1.0);
// }

#version 430 core

out vec4 FragColor;

void main() {
    // Shift coordinates so (0, 0) is at the center of the point
    vec2 coord = gl_PointCoord - vec2(0.5);
    
    // dot(coord, coord) == x² + y² (squared distance)
    // Compare against 0.5² (0.25) to avoid sqrt()
    if (dot(coord, coord) > 0.25) {
        discard;
    }

    FragColor = vec4(1.0, 1.0, 0.5, 1.0);
}
