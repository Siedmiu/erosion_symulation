#version 430 core

out vec4 fColour;
in vec2 fTexCoords;

uniform sampler2D inputTexture;
uniform vec2 screenSize;

//neighbour offsets in pixels, scaled by texelSize at runtime
const vec2 PIXEL_OFFSETS_3x3[9] = vec2[] (
	vec2(-1,  1), vec2(0,  1), vec2(1,  1),
	vec2(-1,  0), vec2(0,  0), vec2(1,  0),
	vec2(-1, -1), vec2(0, -1), vec2(1, -1)
);

const float BLUR_KERNEL_3x3[9] = float[] (
	1.0f, 2.0f, 1.0f,
	2.0f, 4.0f, 2.0f,
	1.0f, 2.0f, 1.0f
);
const float kernelSum = 16.0f;

void main() {
	vec2 texelSize = 1.0f / screenSize;

	vec3 colourRGB = vec3(0.0f);

	for(int i = 0; i < 9; i++) {
		colourRGB += vec3(texture(inputTexture, fTexCoords.st + PIXEL_OFFSETS_3x3[i] * texelSize)) * BLUR_KERNEL_3x3[i];
	}

	fColour = vec4(colourRGB / kernelSum, 1.0f);
	//fColour = texture(inputTexture, fTexCoords);
}