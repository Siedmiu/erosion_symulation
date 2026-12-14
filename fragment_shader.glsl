#version 330 core

out vec4 FragColor;

flat in vec3 FragNormals;

uniform float near;
uniform float far;

//gradient dependent colour
const vec3 FLAT_COLOUR = vec3(0.33f, 0.52f, 0.2f);
const vec3 STEEP_COLOUR = vec3(0.45f, 0.43f, 0.4f);
const float STEEP_NORMAL_Y = 0.75f;
const float FLAT_NORMAL_Y = 0.9f;

//diffusion lighting
const bool DIFFUSION_LIGHTING = true;
const vec3 AMBIENT_INTENSITY = vec3(0.5f);
const vec3 LIGHT_DIRECTION = normalize(vec3(0.2f, 0.6f, 0.5f)); //this will change dynamically in the future
const vec3 LIGHT_COLOUR = vec3(0.4f);

//atmospheric colouring
//it is possible to split the factor for each colour channel
//but the result might be too photo realistic
const bool ATMOSPHERIC_COLOURING = true;
const float ATTENUATION_FACTOR = 0.000001f;
const vec3 FOG_COLOUR = vec3(0.65f, 0.65f, 0.65f);

//z buffer depth linearization function
float linearizeDepth(float depth, float near, float far) {
    return (2.0 * near * far) / (far + near - depth * (far - near));
}

void main()
{
    vec4 surfaceColor = vec4(mix(STEEP_COLOUR, FLAT_COLOUR, smoothstep(STEEP_NORMAL_Y, FLAT_NORMAL_Y, FragNormals.y)), 1.0f);

    if (DIFFUSION_LIGHTING) {
        float diff = max(dot(FragNormals, LIGHT_DIRECTION), 0.0f);
        vec3 diffuse = diff * LIGHT_COLOUR;
        surfaceColor *= vec4(AMBIENT_INTENSITY + diffuse, 1.0f);
    }

    if (ATMOSPHERIC_COLOURING) {
        float depth = gl_FragCoord.z;
        float distance = linearizeDepth(depth, near, far);

        //f(d) = e^(-ATTENUATION_FACTOR * d)
        float fogFactor = exp(-ATTENUATION_FACTOR * distance * distance);
        //f(d) = 1/(1+axx)
        //float fogFactor = 1.0 / (1.0 + ATTENUATION_FACTOR * distance * distance);
        fogFactor = clamp(fogFactor, 0.0, 1.0);

        surfaceColor = vec4(mix(FOG_COLOUR, surfaceColor.rgb, fogFactor), surfaceColor.a);
    }

    FragColor = surfaceColor;
}
