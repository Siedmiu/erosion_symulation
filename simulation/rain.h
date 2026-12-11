#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "flow.h"

const double MM_PER_DAY_TO_M_PER_YEAR = 0.36525;

//daily rain
struct rainRecord {
	int nx = 0, ny = 0, days = 0;
	// terrain cell pos on the rain grid
	//col = a0 + a1 j + a2 i, row = b0 + b1 j + b2 i
	double a[3] = {}, b[3] = {};
	std::vector<float> values;
};

//reads <basePath>.hdr.txt and <basePath>.f32 (stored in mm/day, converted to m/yr)
bool loadRain(const std::string& basePath, rainRecord& rain);

//daily rain rate; bilenear lerp
void rainField(const rainRecord& rain, int day, const grid& g, const std::vector<int>& cells, std::vector<double>& rate);
//average rain
void meanRainField(const rainRecord& rain, const grid& g, const std::vector<int>& cells, std::vector<double>& rate);
//1 rain 0 no
std::vector<uint8_t> wetDays(const rainRecord& rain, const grid& g, const std::vector<int>& cells);
