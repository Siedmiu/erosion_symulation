#version 430 core

out vec4 fColour;
in vec2 fTexCoords;

uniform sampler2D inputTexture;
uniform vec2 screenSize;

//9x9 kernel split into four overlapping 5x5 sectors
const int SECTOR_RADIUS = 4;
const float SECTOR_WEIGHT = 1.0f / float((SECTOR_RADIUS + 1) * (SECTOR_RADIUS + 1));

//sectors: top left, bottom left, top right, bottom right, as pixel direction from the middle pixel
const vec2 SECTOR_DIRECTIONS[4] = vec2[](
    vec2(-1,  1), vec2(-1, -1), vec2(1,  1), vec2(1, -1)
);

//average colour and variance score (length of summed squared deviations) of one sector
void sectorStats(vec2 direction, vec2 texelSize, out vec3 average, out float score) {
    vec3 sum = vec3(0.0f);
    for (int y = 0; y <= SECTOR_RADIUS; y++) {
        for (int x = 0; x <= SECTOR_RADIUS; x++) {
            sum += texture(inputTexture, fTexCoords.st + vec2(x, y) * direction * texelSize).rgb;
        }
    }
    average = sum * SECTOR_WEIGHT;

    //variance = (st. dev.)^2
    vec3 varianceSum = vec3(0.0f);
    for (int y = 0; y <= SECTOR_RADIUS; y++) {
        for (int x = 0; x <= SECTOR_RADIUS; x++) {
            vec3 pixelVariance = texture(inputTexture, fTexCoords.st + vec2(x, y) * direction * texelSize).rgb - average;
            varianceSum += pixelVariance * pixelVariance;
        }
    }
    score = length(varianceSum);
}

void main() {
    vec2 texelSize = 1.0f / screenSize;

    vec3 sectorAverages[4];
    vec4 scores;
    for (int i = 0; i < 4; i++) {
        sectorStats(SECTOR_DIRECTIONS[i], texelSize, sectorAverages[i], scores[i]);
    }

    //choose sector with the lowest variance
    vec4 selection = step(scores, scores.xxxx);
    selection /= dot(selection, vec4(1.0));

    vec3 finalValue = selection.x * sectorAverages[0] + selection.y * sectorAverages[1] + selection.z * sectorAverages[2] + selection.w * sectorAverages[3];

	//output colour
	fColour = vec4(finalValue, 1.0f);
}
