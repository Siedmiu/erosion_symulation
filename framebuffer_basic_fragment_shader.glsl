#version 430 core

out vec4 fColour;
in vec2 fTexCoords;

uniform sampler2D inputTexture;
uniform vec2 screenSize;

const bool BLACK_AND_WHITE = false;
const bool INVERSE_COLOURS = false;
const bool EDGE_DETECTION = false;

//neighbour offsets in pixels, scaled by texelSize at runtime
const vec2 PIXEL_OFFSETS_3x3[9] = vec2[] (
	vec2(-1,  1), vec2(0,  1), vec2(1,  1),
	vec2(-1,  0), vec2(0,  0), vec2(1,  0),
	vec2(-1, -1), vec2(0, -1), vec2(1, -1)
);

const float EDGE_DETECTION_KERNEL_3x3[9] = float[] (
	1.0f,  1.0f, 1.0f,
	1.0f, -8.0f, 1.0f,
	1.0f,  1.0f, 1.0f
);

void main() {
	vec2 texelSize = 1.0f / screenSize;

	if (BLACK_AND_WHITE) {
		vec4 pixel = texture(inputTexture, fTexCoords);
		float intensity = 0.333 * (pixel.r + pixel.g + pixel.b);
		fColour = vec4(vec3(intensity), 1);

	} else if (INVERSE_COLOURS) {
		fColour = vec4(1.0f, 1.0f, 1.0f, 2.0f ) - texture(inputTexture, fTexCoords);

	} else if (EDGE_DETECTION) {
		vec3 colourRGB = vec3(0.0f);
		for(int i = 0; i < 9; i++) {
			colourRGB += vec3(texture(inputTexture, fTexCoords.st + PIXEL_OFFSETS_3x3[i] * texelSize)) * EDGE_DETECTION_KERNEL_3x3[i];
		}
		fColour = vec4(colourRGB, 1.0f);

	} else {
		fColour = texture(inputTexture, fTexCoords);
	}
}