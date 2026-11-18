#version 330 core

out vec4 fColour;
in vec2 fTexCoords;

uniform sampler2D inputTexture;
uniform sampler2D cannyTexture;

//temporary
const float ATTENUATION_FACTOR = 0.00001f;
uniform float near;
uniform float far;
//z buffer depth linearization function
float linearizeDepth(float depth, float near, float far) {
    return (2.0 * near * far) / (far + near - depth * (far - near));
}

void main() {
    const float SPLIT_SCREEN = 0.5;

    //float depth = gl_FragCoord.z;
    //float distance = linearizeDepth(depth, near, far);

    //float distanceFactor = exp(-ATTENUATION_FACTOR * distance * distance);
    //distanceFactor = clamp(distanceFactor, 0.0, 1.0);

    //vec4 cannyColor = texture(cannyTexture, fTexCoords);
    //vec4 inputColor = texture(inputTexture, fTexCoords);

    //fColour = mix(cannyColor, inputColor, distanceFactor);

    if (fTexCoords.x <= SPLIT_SCREEN) {
        fColour = texture(inputTexture, fTexCoords);
    } else {
        fColour = texture(cannyTexture, fTexCoords);
    }

}