#pragma once
#include <string>
#include <vector>

//terrain file; metres, row 0 = north
struct terrainGrid {
	int nx = 0, ny = 0;
	double dx = 0.0, dy = 0.0;
	//TWD97 / TM2 coordinates of the centre (0, 0)
	double e0 = 0.0, n0 = 0.0;
	float noData = -9999.0f;
	std::vector<float> heights;
};

bool loadTerrainGrid(const std::string& basePath, terrainGrid& grid);

//load map; cropped or padded with noDataValue
bool loadTerrain(const std::string& basePath, std::vector<float>& heightMap, int mapWidth, int mapLength, float metresPerCell, float noDataValue);