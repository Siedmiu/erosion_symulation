#version 430 core

layout(points) in;
layout(triangle_strip, max_vertices = 6) out;

in vec4 v_cornerHeights[];

flat out vec3 FragNormals;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

//cells below this are outside the map / or no data
const float NO_DATA_THRESHOLD = -1.0e29f;

const bool CALCULATE_CURVATURE = false;
const float WORLD_CURVATURE_RATE = 0.002f;

void createVertex(vec3 position, vec3 normal);
void createTriangle(vec3 a, vec3 b, vec3 c);

void main() {
	vec4 h = v_cornerHeights[0];
	if (min(min(h.x, h.y), min(h.z, h.w)) < NO_DATA_THRESHOLD) return;

	vec3 basePos = gl_in[0].gl_Position.xyz;
	vec3 p00 = basePos + vec3(0.0f, h.x, 0.0f);
	vec3 p10 = basePos + vec3(1.0f, h.y, 0.0f);
	vec3 p01 = basePos + vec3(0.0f, h.z, 1.0f);
	vec3 p11 = basePos + vec3(1.0f, h.w, 1.0f);

	//counter clockwise from above
	if (h.x + h.w < h.y + h.z) {
		createTriangle(p00, p11, p10);
		createTriangle(p00, p01, p11);
	} else { //cell split along lower diagonal to avoid holes
		createTriangle(p00, p01, p10);
		createTriangle(p10, p01, p11);
	}
}

void createTriangle(vec3 a, vec3 b, vec3 c) {
	vec3 normal = normalize(cross(b - a, c - a));

	createVertex(a, normal);
	createVertex(b, normal);
	createVertex(c, normal);
	EndPrimitive();
}

void createVertex(vec3 position, vec3 normal) {
	vec4 vertexPos = vec4(position, 1.0);

	if (CALCULATE_CURVATURE) {
		vec4 posView = view * model * vertexPos;

		float fragmentDist = length(posView.xyz);
		float curvedY = posView.y - WORLD_CURVATURE_RATE * fragmentDist * fragmentDist;
		posView.y = curvedY;

		gl_Position = projection * posView;
	} else
	gl_Position = projection * view * model * vertexPos;

	FragNormals = normal;
	EmitVertex();
}
