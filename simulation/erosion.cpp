#include "erosion.h"
#include <cmath>

void erodeImplicit(const std::vector<int>& stack, const std::vector<int>& receiver, const std::vector<double>& length,
	const std::vector<double>& discharge, const std::vector<double>& uplift, const streamPowerParams& p, double dt, std::vector<double>& h) {
	const bool hasUplift = !uplift.empty();
	const double thresholdDepth = p.psi * dt;

	for (int i : stack) {
		const int r = receiver[i];
		if (r == i) {
			//outlet (no uplift) or pit: only rises
			if (hasUplift) h[i] += uplift[i] * dt;
			continue;
		}

		const double hr = h[r];
		const double hi = h[i] + (hasUplift ? uplift[i] * dt : 0.0);
		if (hi <= hr || discharge[i] <= 0.0) {
			h[i] = hi;
			continue;
		}

		const double F = p.K * std::pow(discharge[i], DISCHARGE_EXPONENT) * dt / length[i];
		const double he = (hi + thresholdDepth + F * hr) / (1.0 + F);
		h[i] = (F * (he - hr) > thresholdDepth) ? he : hi;
	}
}
