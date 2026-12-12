#version 460 core

flat in vec4 vertexColor;
out vec4 fragmentColor;

void main() {
	vec2 pointCoordinate = gl_PointCoord - vec2(0.5);
	if (dot(pointCoordinate, pointCoordinate) > 0.25)
		discard;
	fragmentColor = vertexColor;
}
