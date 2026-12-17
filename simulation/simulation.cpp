//  g++ -std=c++17 -O2 -Ibuild/glad/include *.cpp simulation/*.cpp build/glad.o -lglfw3 -o build/erosion_symulation.exe

#include "simulation.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <iostream>

#include "../terrain_loader.h"
#include "../asset_path.h"

namespace {
	const double DT = 5.0; //number of model years per rain day
	const double RATE = 4.5; //erodibility K, around RATE mm/yr
	const double THETA = 1.0; //sets erosion threshold psi to THETA * the river erosion
	const double UPLIFT = 0.0; //uplift of tectonic plates in mm/yr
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
	const std::vector<int> edge = boundaryCells(g, active);
	flowNetwork whole;
	whole.build(g, h, active, edge);
	const double cellArea = g.dx * g.dx;
	std::vector<double> area;
	accumulate(whole.drainStack, whole.drainReceiver, std::vector<double>(g.size(), cellArea), area);

	// catchment = everything that drains to the edge cell with the largest area
	// so only the full catchment for the terrain data is simulated and the cutoff catchments are frozen
	outlet = -1;
	for (int e : edge) {
		if (outlet < 0 || area[e] > area[outlet]) outlet = e;
	}
	upstreamMask(whole.drainStack, whole.drainReceiver, outlet, mask);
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
	net.build(g, h, mask, { outlet });
	//discharge = rain * cell area, += downstream
	const double cellArea = g.dx * g.dx;
	weight.assign(g.size(), 0.0);
	for (int c : cells) weight[c] = rainRate[c] * cellArea;
	accumulate(net.drainStack, net.drainReceiver, weight, Q);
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
	accumulate(net.drainStack, net.drainReceiver, std::vector<double>(g.size(), g.dx * g.dx), area);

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

simulationThread::~simulationThread() {
	stopRequested = true;
	if (worker.joinable()) worker.join();
}

void simulationThread::start() {
	worker = std::thread(&simulationThread::run, this);
}

bool simulationThread::takeHeights(std::vector<double>& heights, int& nx, int& ny) {
	std::lock_guard<std::mutex> guard(lock);
	if (!fresh) return false;
	heights.swap(latest);
	nx = latestNx;
	ny = latestNy;
	fresh = false;
	return true;
}

void simulationThread::run() {
	simulation sim;
	if (!sim.loadTerrain(assetPath("terrain_data/data/liwu"))) return;
	sim.selectCatchment();
	if (!sim.loadRain(assetPath("rain_data/data/liwu_rain"))) return;

	//K and psi based on RATE and THETA calculated on start terrain
	const double K = RATE * 1e-3 / sim.meanDischargeSlopeIndex();
	const double psi = THETA > 0.0 ? THETA * sim.medianChannelErosion(K) : 0.0;

	simulationParams p;
	p.erosion = { K, psi };
	p.uplift = UPLIFT * 1e-3;
	p.dt = DT;
	sim.configure(p);

	//one loop over the rain data
	long long steps = sim.erosionSteps();
	for (int day = 0; day < sim.recordDays() && !stopRequested; day++) {
		sim.runDays(1);
		if (sim.erosionSteps() == steps) continue;
		steps = sim.erosionSteps();

		std::lock_guard<std::mutex> guard(lock);
		latest = sim.heights();
		latestNx = sim.getGrid().nx;
		latestNy = sim.getGrid().ny;
		fresh = true;
	}
	if (!stopRequested) std::cout << "Simulation finished: " << sim.time() << " years, mean erosion " << sim.meanErosionDepth() << " m" << std::endl;
}
