#include "terrain_loader.h"
#include <iostream>
#include <fstream>
#include <algorithm>
#include <cmath>

bool loadTerrainGrid(const std::string& basePath, terrainGrid& grid) {
	//header: nx ny dx dy e0 n0 nodata nx, ny in points, dx, dy cell size in metres
	std::ifstream header(basePath + ".hdr.txt");
	long long nx = 0, ny = 0;
	terrainGrid g;

	if (!(header >> nx >> ny >> g.dx >> g.dy >> g.e0 >> g.n0 >> g.noData)) {
		std::cerr << "Cannot read terrain header" << std::endl;
		return false;
	}
	if (nx < 2 || ny < 2 || g.dx <= 0.0 || g.dy <= 0.0) {
		std::cerr << "Invalid terrain header" << std::endl;
		return false;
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

	g.nx = (int)nx;
	g.ny = (int)ny;
	g.heights.resize(size_t(nx) * ny);
	data.seekg(0);
	if (!data.read(reinterpret_cast<char*>(g.heights.data()), std::streamsize(expectedBytes))) {
		std::cerr << "Cannot read terrain data: " << basePath << ".f32" << std::endl;
		return false;
	}

	grid = std::move(g);
	return true;
}

bool loadTerrain(const std::string& basePath, std::vector<float>& heightMap, int mapWidth, int mapLength, float metresPerCell, float noDataValue) {
	terrainGrid g;
	if (!loadTerrainGrid(basePath, g)) return false;

	if (std::abs(g.dx - metresPerCell) > 0.001 || std::abs(g.dy - metresPerCell) > 0.001) {
		std::cerr << "Warning: terrain cell " << g.dx << " x " << g.dy << " m does not match map scale " << metresPerCell << " m" << std::endl;
	}

	const int copyWidth = std::min(g.nx, mapWidth);
	const int copyLength = std::min(g.ny, mapLength);
	if (g.nx > mapWidth || g.ny > mapLength) {
		std::cerr << "Warning: terrain cropped" << std::endl;
	}

	std::vector<float> heights(size_t(mapWidth) * mapLength, noDataValue);
	const float heightScale = 1.0f / metresPerCell;

	for (int y = 0; y < copyLength; y++) {
		const float* source = g.heights.data() + size_t(g.nx) * y;
		float* row = heights.data() + size_t(mapWidth) * y;
		for (int x = 0; x < copyWidth; x++) {
			row[x] = (source[x] == g.noData) ? noDataValue : source[x] * heightScale;
		}
	}

	heightMap = std::move(heights);
	std::cout << "Loaded terrain " << g.nx << " x " << g.ny << " points, cell " << g.dx << " m" << std::endl;
	return true;
}
