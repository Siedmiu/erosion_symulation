//  g++ -std=c++17 -O2 simulation/simulation.cpp simulation/flow.cpp simulation/erosion.cpp simulation/rain.cpp terrain_loader.cpp asset_path.cpp -o build/simulation.exe

// --loops N -> number of loops over the rain data
// --dt Y -> number of model years per rain day
// --rate R -> erodibility K, around R mm/yr
// --theta T -> sets erosion threshold psi to T times the river erosion
// --uplift U -> uplift of tectonic plates in mm/yr

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <string>
#include <vector>

#include "erosion.h"
#include "flow.h"
#include "rain.h"
#include "../terrain_loader.h"
#include "../asset_path.h"

struct simulationParams {
	streamPowerParams erosion; //K and psi

	double uplift = 0.0;
	double dt = 5.0; //model years per rain day
};

class simulation {
public:
	bool loadTerrain(const std::string& basePath); //load terrain heights
	void selectCatchment(); //find water catchments to freeze their heights
	bool loadRain(const std::string& basePath); // load rain data
	
	void configure(const simulationParams& params); //set configured parameters
	
	void runDays(long long days); //simulate for given number of rain days

	double meanDischargeSlopeIndex(); //average of Q^m S over the catchment, to calculate mean erosion rate K and psi
	double medianChannelErosion(double K, double minArea = 1e6); //median erosion rate K Q^m S of river cells

	int recordDays() const { return rainData.days; }
	double time() const { return timeYears; }
	long long erosionSteps() const { return wetSteps; } // rain days simulated
	double meanErosionDepth() const; //average lowering of the catchment in meters

private:
	grid g;
	std::vector<double> h, h0;
	std::vector<uint8_t> active, mask; //mask = catchment cells
	std::vector<int> cells;
	int outlet = -1;

	flowNetwork net;
	std::vector<double> Q, rain, weight, upliftRate;

	rainRecord rainData;
	std::vector<uint8_t> wet;
	simulationParams params;

	long long days = 0, wetSteps = 0;
	double timeYears = 0.0;

	long long advance(long long maxDays); //simulates one day / run of dry days; returns number of days done
	void upliftOnly(double duration);
	void route(const std::vector<double>& rainRate);// water flow direction, discharge Q of rain rate
};

namespace {
	void usage() {
		std::printf("options: --loops N --dt Y --rate R --theta T --uplift U\n");
	}
}

bool simulation::loadTerrain(const std::string& basePath) {
	terrainGrid terrain;
	if (!loadTerrainGrid(basePath, terrain)) return false;
	if (std::abs(terrain.dx - terrain.dy) > 1e-6) {
		std::cerr << "Warning: cells are not square" << std::endl;
	}

	g = grid{ terrain.nx, terrain.ny, terrain.dx };
	h.assign(g.size(), 0.0);
	active.assign(g.size(), 0);
	for (size_t i = 0; i < g.size(); i++) {
		active[i] = terrain.heights[i] != terrain.noData;
		if (active[i]) h[i] = terrain.heights[i];
	}
	h0 = h;
	mask.assign(g.size(), 0);
	cells.clear();
	outlet = -1;
	days = wetSteps = 0;
	timeYears = 0.0;
	std::cout << "Simulation terrain " << g.nx << " x " << g.ny << " cells of " << g.dx << " m" << std::endl;
	return true;
}

void simulation::selectCatchment() {
	//water may leave at any cell on the edge of the map
	flowNetwork whole;
	whole.build(g, h, active, boundaryCells(g, active), false);
	const double cellArea = g.dx * g.dx;
	std::vector<double> area;
	accumulate(whole.stack, whole.receiver, std::vector<double>(g.size(), cellArea), area);

	outlet = -1;
	for (int b : whole.baseNodes) {
		if (outlet < 0 || area[b] > area[outlet]) outlet = b;
	}
	upstreamMask(whole.stack, whole.receiver, outlet, mask);
	cells.clear();
	for (size_t i = 0; i < g.size(); i++) {
		if (mask[i]) cells.push_back((int)i);
	}
}

bool simulation::loadRain(const std::string& basePath) {
	if (!::loadRain(basePath, rainData)) return false;
	wet = wetDays(rainData, g, cells);
	return true;
}

void simulation::configure(const simulationParams& p) {
	params = p;
	upliftRate.clear();
	if (p.uplift != 0.0) {
		upliftRate.assign(g.size(), 0.0);
		for (int c : cells) {
			if (c != outlet) upliftRate[c] = p.uplift;
		}
	}
	rain.assign(g.size(), 0.0);
	weight.assign(g.size(), 0.0);
}

void simulation::upliftOnly(double duration) {
	if (params.uplift == 0.0) return;
	const double rise = params.uplift * duration;
	for (int c : cells) {
		if (c != outlet) h[c] += rise;
	}
}

void simulation::route(const std::vector<double>& rainRate) {
	//flow on the catchment, water leaves only at the outlet
	net.build(g, h, mask, { outlet }, true);
	//discharge = rain * cell area, += downstream
	const double cellArea = g.dx * g.dx;
	weight.assign(g.size(), 0.0);
	for (int c : cells) weight[c] = rainRate[c] * cellArea;
	accumulate(net.stack, net.receiver, weight, Q);
}

long long simulation::advance(long long maxDays) {
	//rain day loop
	const int d = int(days % rainData.days);
	long long used = 1;
	if (!wet[d]) {
		//no rain -> concatonate dry days; keep uplift
		while (used < maxDays && used < rainData.days && !wet[(days + used) % rainData.days]) used++;
		for (long long k = 0; k < used; k++) upliftOnly(params.dt);
	} else {
		rainField(rainData, d, g, cells, rain);
		route(rain);
		erodeImplicit(net.stack, net.receiver, net.length, Q, upliftRate, params.erosion, params.dt, h);
		wetSteps++;
	}
	days += used;
	timeYears = days * params.dt;
	return used;
}

void simulation::runDays(long long count) {
	const long long target = days + count;
	while (days < target) advance(target - days);
}

double simulation::meanDischargeSlopeIndex() {
	std::vector<double> rate(g.size(), 0.0);
	meanRainField(rainData, g, cells, rate);
	route(rate);

	double sum = 0.0;
	for (int c : cells) {
		const int r = net.receiver[c];
		if (r == c) continue;
		sum += std::pow(Q[c], DISCHARGE_EXPONENT) * std::max(0.0, (h[c] - h[r]) / net.length[c]);
	}
	return sum / cells.size();
}

double simulation::medianChannelErosion(double K, double minArea) {
	std::vector<double> rate(g.size(), 0.0);
	meanRainField(rainData, g, cells, rate);
	route(rate);
	std::vector<double> area;
	accumulate(net.stack, net.receiver, std::vector<double>(g.size(), g.dx * g.dx), area);

	std::vector<double> rates;
	for (int c : cells) {
		const int r = net.receiver[c];
		if (r == c || area[c] <= minArea) continue;
		rates.push_back(K * std::pow(Q[c], DISCHARGE_EXPONENT) * std::max(0.0, (h[c] - h[r]) / net.length[c]));
	}
	if (rates.empty()) return 0.0;
	std::nth_element(rates.begin(), rates.begin() + rates.size() / 2, rates.end());
	return rates[rates.size() / 2];
}

double simulation::meanErosionDepth() const {
	double sum = 0.0;
	for (int c : cells) sum += h0[c] - h[c];
	return cells.empty() ? 0.0 : sum / cells.size();
}

int main(int argc, char** argv) {
	int loops = 1;
	double dt = 5.0, rate = 4.5, theta = 0.0, uplift = 0.0;

	for (int a = 1; a < argc; a++) {
		const std::string key = argv[a];
		if (a + 1 >= argc) {
			usage();
			return 1;
		}
		const char* value = argv[++a];
		if (key == "--loops") loops = std::atoi(value);
		else if (key == "--dt") dt = std::atof(value);
		else if (key == "--rate") rate = std::atof(value);
		else if (key == "--theta") theta = std::atof(value);
		else if (key == "--uplift") uplift = std::atof(value);
		else {
			usage();
			return 1;
		}
	}
	if (loops < 1 || dt <= 0.0) {
		usage();
		return 1;
	}

	simulation sim;
	if (!sim.loadTerrain(assetPath("terrain_data/data/liwu"))) return 1;
	sim.selectCatchment();
	if (!sim.loadRain(assetPath("rain_data/data/liwu_rain"))) return 1;

	//K and psi based on --rate --theta calculated on start terrain
	const double K = rate * 1e-3 / sim.meanDischargeSlopeIndex();
	const double psi = theta > 0.0 ? theta * sim.medianChannelErosion(K) : 0.0;

	simulationParams p;
	p.erosion = { K, psi };
	p.uplift = uplift * 1e-3;
	p.dt = dt;
	sim.configure(p);

	const int days = sim.recordDays();
	//std::printf("K %.4e (mean lowering %.2f mm/yr with the mean rain), m %.2f, psi %.4e m/yr (theta %.2f), U %.2f mm/yr, dt %.2f yr\n", K, rate, DISCHARGE_EXPONENT, psi, theta, uplift, dt);
	//std::printf("%d loop(s) of %d days = %.0f yr each\n", loops, days, days * dt);

	for (int loop = 1; loop <= loops; loop++) sim.runDays(days);
	return 0;
}
