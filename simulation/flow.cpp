#include "flow.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <queue>
#include <utility>

namespace {
	//8 neighbours, orthogonal then rest should be faster
	const int NEIGHBOUR_DX[8] = { 1, -1, 0, 0, 1, -1, 1, -1 };
	const int NEIGHBOUR_DY[8] = { 0, 0, 1, -1, 1, 1, -1, -1 };
	const double SQRT2 = 1.4142135623730951;
}

void computeDonors(const std::vector<int>& receiver, donorList& list) {
	const int n = (int)receiver.size();

	//number of donors of each cell
	list.count.assign(n, 0);
	for (int i = 0; i < n; i++) list.count[receiver[i]]++;

	//pos of donors of each cell in the array
	list.start.resize(size_t(n) + 1);
	list.start[n] = n;
	for (int i = n - 1; i >= 0; i--) list.start[i] = list.start[i + 1] - list.count[i];

	// donors, w = how many are already placed for each receiver
	list.donors.resize(n);
	std::vector<int> w(n, 0);
	for (int i = 0; i < n; i++) {
		const int r = receiver[i];
		list.donors[list.start[r] + w[r]] = i;
		w[r]++;
	}
}

void computeStack(const std::vector<int>& baseNodes, const donorList& list, std::vector<int>& stack) {
	stack.clear();
	stack.reserve(list.donors.size());
	std::vector<int> work;

	for (int base : baseNodes) {
		work.push_back(base);
		while (!work.empty()) {
			const int node = work.back();
			work.pop_back();
			stack.push_back(node);
			//pushed in reverse, donors visited in listed order
			for (int k = list.start[node + 1] - 1; k >= list.start[node]; k--) {
				const int donor = list.donors[k];
				if (donor != node) work.push_back(donor);
			}
		}
	}
}

void accumulate(const std::vector<int>& stack, const std::vector<int>& receiver, const std::vector<double>& weight, std::vector<double>& out) {
	out.assign(receiver.size(), 0.0);
	for (int i : stack) out[i] = weight[i];
	for (size_t k = stack.size(); k-- > 0;) {
		const int i = stack[k];
		const int r = receiver[i];
		if (r != i) out[r] += out[i];
	}
}

void computeReceiversD8(const grid& g, const std::vector<double>& z, const std::vector<uint8_t>& active, std::vector<int>& receiver, std::vector<double>& length) {
	const size_t n = g.size();
	receiver.resize(n);
	length.assign(n, 0.0);

	double distance[8], reciprocal[8];
	for (int k = 0; k < 8; k++) {
		distance[k] = (k < 4) ? g.dx : SQRT2 * g.dx;
		reciprocal[k] = 1.0 / distance[k];
	}

	for (int y = 0; y < g.ny; y++) {
		for (int x = 0; x < g.nx; x++) {
			const int i = x + g.nx * y;
			receiver[i] = i;
			if (!active[i]) continue;

			double steepest = 0.0;
			int best = -1;
			for (int k = 0; k < 8; k++) {
				const int nx = x + NEIGHBOUR_DX[k], ny = y + NEIGHBOUR_DY[k];
				if (nx < 0 || ny < 0 || nx >= g.nx || ny >= g.ny) continue;
				const int j = nx + g.nx * ny;
				if (!active[j]) continue;
				// near 0 tiny slopes
				const double drop = z[i] - z[j];
				if (!(drop > 0.0)) continue;
				const double slope = drop * reciprocal[k];
				if (best < 0 || slope > steepest) {
					steepest = slope;
					best = k;
				}
			}
			if (best >= 0) {
				receiver[i] = (x + NEIGHBOUR_DX[best]) + g.nx * (y + NEIGHBOUR_DY[best]);
				length[i] = distance[best];
			}
		}
	}
}

std::vector<int> boundaryCells(const grid& g, const std::vector<uint8_t>& active) {
	std::vector<int> cells;
	for (int y = 0; y < g.ny; y++) {
		for (int x = 0; x < g.nx; x++) {
			const int i = x + g.nx * y;
			if (!active[i]) continue;
			bool edge = false;
			for (int k = 0; k < 8 && !edge; k++) {
				const int nx = x + NEIGHBOUR_DX[k], ny = y + NEIGHBOUR_DY[k];
				edge = nx < 0 || ny < 0 || nx >= g.nx || ny >= g.ny || !active[nx + g.nx * ny];
			}
			if (edge) cells.push_back(i);
		}
	}
	return cells;
}

void flowNetwork::build(const grid& g, const std::vector<double>& h, const std::vector<uint8_t>& active, const std::vector<int>& outlets) {
	computeReceiversD8(g, h, active, receiver, length);
	for (int o : outlets) {
		receiver[o] = o;
		length[o] = 0.0;
	}

	//donors and stack
	baseNodes.clear();
	for (size_t i = 0; i < receiver.size(); i++) {
		if (active[i] && receiver[i] == (int)i) baseNodes.push_back((int)i);
	}
	computeDonors(receiver, donors);
	computeStack(baseNodes, donors, stack);

	connectPits(g, h, active, outlets);
	std::vector<int> drainBase;
	for (size_t i = 0; i < drainReceiver.size(); i++) {
		if (active[i] && drainReceiver[i] == (int)i) drainBase.push_back((int)i);
	}
	computeDonors(drainReceiver, drainDonors);
	computeStack(drainBase, drainDonors, drainStack);
}

void flowNetwork::connectPits(const grid& g, const std::vector<double>& h, const std::vector<uint8_t>& active, const std::vector<int>& outlets) {
	drainReceiver = receiver;

	//base node is the catchment of every cell
	// catchment may be a outlet or a pit of water.
	std::vector<int> catchment(g.size(), -1);
	for (int i : stack) catchment[i] = (receiver[i] == i) ? i : catchment[receiver[i]];

	//alternative metod to calculate the catchment area (optional)
	//flood fill terrain from outlets up, its catchment is first
	std::vector<uint8_t> reached(g.size(), 0), entered(g.size(), 0);
	std::vector<int> from(g.size(), -1);
	using entry = std::pair<double, int>;
	std::priority_queue<entry, std::vector<entry>, std::greater<entry>> open;
	for (int o : outlets) {
		reached[o] = 1;
		entered[o] = 1;
		open.emplace(h[o], o);
	}
	while (!open.empty()) {
		const double level = open.top().first;
		const int c = open.top().second;
		open.pop();
		const int b = catchment[c];
		if (!entered[b]) {
			entered[b] = 1;
			drainReceiver[b] = from[c];
		}

		const int x = c % g.nx, y = c / g.nx;
		for (int k = 0; k < 8; k++) {
			const int nx = x + NEIGHBOUR_DX[k], ny = y + NEIGHBOUR_DY[k];
			if (nx < 0 || ny < 0 || nx >= g.nx || ny >= g.ny) continue;
			const int j = nx + g.nx * ny;
			if (!active[j] || reached[j]) continue;
			reached[j] = 1;
			from[j] = c;
			open.emplace(std::max(level, h[j]), j);
		}
	}
}

void upstreamMask(const std::vector<int>& stack, const std::vector<int>& receiver, int node, std::vector<uint8_t>& mask) {
	mask.assign(receiver.size(), 0);
	for (int i : stack) {
		const int r = receiver[i];
		mask[i] = (i == node) || (r != i && mask[r]);
	}
}
