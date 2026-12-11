#include "rain.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <iostream>

namespace {
	// 4 surrounding rain cells
	struct rainStencil {
		int cell[4];
		double weight[4];
	};

	rainStencil stencilAt(const rainRecord& rain, int j, int i) {
		const double u = std::clamp(rain.a[0] + rain.a[1] * j + rain.a[2] * i, 0.0, double(rain.nx - 1));
		const double v = std::clamp(rain.b[0] + rain.b[1] * j + rain.b[2] * i, 0.0, double(rain.ny - 1));
		const int c0 = std::min((int)u, rain.nx - 2);
		const int r0 = std::min((int)v, rain.ny - 2);
		const double fu = u - c0, fv = v - r0;

		rainStencil s;
		s.cell[0] = r0 * rain.nx + c0;
		s.cell[1] = s.cell[0] + 1;
		s.cell[2] = s.cell[0] + rain.nx;
		s.cell[3] = s.cell[2] + 1;
		s.weight[0] = (1.0 - fu) * (1.0 - fv);
		s.weight[1] = fu * (1.0 - fv);
		s.weight[2] = (1.0 - fu) * fv;
		s.weight[3] = fu * fv;
		return s;
	}

	template <typename T> void interpolate(const rainRecord& rain, const T* values, const grid& g, const std::vector<int>& cells, std::vector<double>& rate) {
		for (int c : cells) {
			const rainStencil s = stencilAt(rain, c % g.nx, c / g.nx);
			rate[c] = s.weight[0] * values[s.cell[0]] + s.weight[1] * values[s.cell[1]] + s.weight[2] * values[s.cell[2]] + s.weight[3] * values[s.cell[3]];
		}
	}
}

bool loadRain(const std::string& basePath, rainRecord& rain) {
	// nx ny ndays a0 a1 a2 b0 b1 b2
	std::ifstream header(basePath + ".hdr.txt");
	rainRecord r;
	if (!(header >> r.nx >> r.ny >> r.days >> r.a[0] >> r.a[1] >> r.a[2] >> r.b[0] >> r.b[1] >> r.b[2])) {
		std::cerr << "Cannot read rain header: " << basePath << ".hdr.txt" << std::endl;
		return false;
	}
	if (r.nx < 2 || r.ny < 2 || r.days < 1) {
		std::cerr << "Invalid rain header" << std::endl;
		return false;
	}

	std::ifstream data(basePath + ".f32", std::ios::binary | std::ios::ate);
	if (!data) {
		std::cerr << "Cannot open rain data: " << basePath << ".f32" << std::endl;
		return false;
	}
	const long long expectedBytes = (long long)r.nx * r.ny * r.days * (long long)sizeof(float);
	if ((long long)data.tellg() != expectedBytes) {
		std::cerr << "Rain data size mismatch" << std::endl;
		return false;
	}
	r.values.resize(size_t(r.nx) * r.ny * r.days);
	data.seekg(0);
	if (!data.read(reinterpret_cast<char*>(r.values.data()), std::streamsize(expectedBytes))) {
		std::cerr << "Cannot read rain data" << std::endl;
		return false;
	}
	for (float& v : r.values) {
		if (!(v >= 0.0f) || !std::isfinite(v)) {
			std::cerr << "Rain data has missing or negative values" << std::endl;
			return false;
		}
		v = float(double(v) * MM_PER_DAY_TO_M_PER_YEAR);
	}

	rain = std::move(r);
	std::cout << "Loaded rain record " << rain.nx << " x " << rain.ny << " cells, " << rain.days << " days" << std::endl;
	return true;
}

void rainField(const rainRecord& rain, int day, const grid& g, const std::vector<int>& cells, std::vector<double>& rate) {
	interpolate(rain, rain.values.data() + size_t(day) * rain.nx * rain.ny, g, cells, rate);
}

void meanRainField(const rainRecord& rain, const grid& g, const std::vector<int>& cells, std::vector<double>& rate) {
	const size_t perDay = size_t(rain.nx) * rain.ny;
	std::vector<double> mean(perDay, 0.0);
	for (int d = 0; d < rain.days; d++) {
		for (size_t k = 0; k < perDay; k++) mean[k] += rain.values[d * perDay + k];
	}
	for (double& v : mean) v /= rain.days;
	interpolate(rain, mean.data(), g, cells, rate);
}

std::vector<uint8_t> wetDays(const rainRecord& rain, const grid& g, const std::vector<int>& cells) {
	const size_t perDay = size_t(rain.nx) * rain.ny;
	//rain cells that some terrain cell takes rain from
	std::vector<uint8_t> used(perDay, 0);
	for (int c : cells) {
		const rainStencil s = stencilAt(rain, c % g.nx, c / g.nx);
		for (int k = 0; k < 4; k++) {
			if (s.weight[k] > 0.0) used[s.cell[k]] = 1;
		}
	}
	std::vector<uint8_t> wet(rain.days, 0);
	for (int d = 0; d < rain.days; d++) {
		for (size_t k = 0; k < perDay && !wet[d]; k++) wet[d] = used[k] && rain.values[d * perDay + k] > 0.0f;
	}
	return wet;
}
