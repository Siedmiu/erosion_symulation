#pragma once
#include <string>
#include <vector>

bool loadTerrain(const std::string& basePath, std::vector<float>& heightMap, int mapWidth, int mapLength, float metresPerCell, float noDataValue);