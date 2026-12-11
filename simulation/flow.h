#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>

//cells numbered x + nx * y
// all donors share one array
struct donorList {
	std::vector<int> count; //d, donors in each cell
	std::vector<int> start; //delta
	std::vector<int> donors; //D
};

void computeDonors(const std::vector<int>& receiver, donorList& list);

// tree stack of all cells; every cell comes after its receiver
void computeStack(const std::vector<int>& baseNodes, const donorList& list, std::vector<int>& stack);

// weight added upstream: out[i] = weight[i] + out (all donors of i)
// weight = rain * cell area
void accumulate(const std::vector<int>& stack, const std::vector<int>& receiver, const std::vector<double>& weight, std::vector<double>& out);

struct grid {
	int nx = 0, ny = 0;
	double dx = 1.0;

	size_t size() const { return size_t(nx) * size_t(ny); }
};

//receiver = steepest of 8 neighbours; length[i] = distance to receiver
void computeReceiversD8(const grid& g, const std::vector<double>& z, const std::vector<uint8_t>& active, std::vector<int>& receiver, std::vector<double>& length);

//fills pits so water can flow out (priority-flood + epsilon)
void priorityFloodEpsilon(const grid& g, const std::vector<double>& h, const std::vector<uint8_t>& active, const std::vector<int>& seeds, std::vector<double>& filled);

//active cells on grid edge or next to inactive cell
std::vector<int> boundaryCells(const grid& g, const std::vector<uint8_t>& active);

//where water flows on one surface: receivers, donors and stack
struct flowNetwork {
	std::vector<int> receiver;
	std::vector<double> length;
	donorList donors;
	std::vector<int> stack;
	std::vector<int> baseNodes;
	std::vector<double> filled;

	//seeds = cells where water may leave terrain
	void build(const grid& g, const std::vector<double>& h, const std::vector<uint8_t>& active, const std::vector<int>& seeds, bool seedsAreBase);
};

//1 -> cell whose water flows through it
void upstreamMask(const std::vector<int>& stack, const std::vector<int>& receiver, int node, std::vector<uint8_t>& mask);
