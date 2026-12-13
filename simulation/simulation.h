#pragma once
#include <atomic>
#include <cstdint>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include "erosion.h"
#include "flow.h"
#include "rain.h"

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
	const std::vector<double>& heights() const { return h; } //current heights in meters
	const grid& getGrid() const { return g; }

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

//runs one loop over the rain data in its own thread, next to the renderer
class simulationThread {
public:
	~simulationThread(); //stops the simulation and waits for the thread
	void start();
	//true if the terrain eroded since the last call, then heights [m] of the nx x ny grid are copied out
	bool takeHeights(std::vector<double>& heights, int& nx, int& ny);

private:
	std::thread worker;
	std::atomic<bool> stopRequested{ false };
	std::mutex lock;
	std::vector<double> latest;
	int latestNx = 0, latestNy = 0;
	bool fresh = false;

	void run();
};
