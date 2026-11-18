#version 430 core

out vec4 fColour;
in vec2 fTexCoords;

uniform sampler2D screenTexture0;

void main() {
	vec4 pixel = texture(screenTexture0, fTexCoords);
	float intensity = 0.333 * (pixel.r + pixel.g + pixel.b);
	fColour = vec4(vec3(intensity), 1);
}