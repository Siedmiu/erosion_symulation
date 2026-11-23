#include "terrain_loader.h"
#include <iostream>
#include <fstream>
#include <algorithm>
#include <cmath>

bool loadTerrain(const std::string& basePath, std::vector<float>& heightMap, int mapWidth, int mapLength, float metresPerCell, float noDataValue) {
	//header: nx ny dx dy e0 n0 nodata nx, ny in points, dx, dy cell size in metres
	std::ifstream header(basePath + ".hdr.txt");
	long long nx = 0, ny = 0;
	float dx = 0.0f, dy = 0.0f, fileNoData = 0.0f;
	double e0 = 0.0, n0 = 0.0;

	if (!(header >> nx >> ny >> dx >> dy >> e0 >> n0 >> fileNoData)) {
		std::cerr << "Cannot read terrain header" << std::endl;
		return false;
	}
	if (nx < 2 || ny < 2 || dx <= 0.0f || dy <= 0.0f) {
		std::cerr << "Invalid terrain header" << std::endl;
		return false;
	}
	if (std::abs(dx - metresPerCell) > 0.001f || std::abs(dy - metresPerCell) > 0.001f) {
		std::cerr << "Warning: terrain cell " << dx << " x " << dy << " m does not match map scale " << metresPerCell << " m, terrain will be distorted" << std::endl;
	}

	std::ifstream data(basePath + ".f32", std::ios::binary | std::ios::ate);
	if (!data) {
		std::cerr << "Cannot open terrain data" << std::endl;
		return false;
	}
	const long long expectedBytes = nx * ny * (long long)sizeof(float);
	if ((long long)data.tellg() != expectedBytes) {
		std::cerr << "Terrain data size mismatch" << std::endl;
		return false;
	}

	const int copyWidth = (int)std::min<long long>(nx, mapWidth);
	const int copyLength = (int)std::min<long long>(ny, mapLength);
	if (nx > mapWidth || ny > mapLength) {
		std::cerr << "Warning: terrain cropped" << std::endl;
	}

	std::vector<float> heights(size_t(mapWidth) * mapLength, noDataValue);
	const float heightScale = 1.0f / metresPerCell;

	for (int y = 0; y < copyLength; y++) {
		float* row = heights.data() + size_t(mapWidth) * y;
		data.seekg(std::streamoff(y * nx * (long long)sizeof(float)));
		if (!data.read(reinterpret_cast<char*>(row), std::streamsize(copyWidth) * sizeof(float))) {
			std::cerr << "Cannot read terrain data row " << y << ": " << basePath << ".f32" << std::endl;
			return false;
		}

		for (int x = 0; x < copyWidth; x++) {
			row[x] = (row[x] == fileNoData) ? noDataValue : row[x] * heightScale;
		}
	}

	heightMap = std::move(heights);
	std::cout << "Loaded terrain " << nx << " x " << ny << " points, cell " << dx << " m" << std::endl;
	return true;
}
