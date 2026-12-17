#pragma once
#include <vector>

//river erosion -> stream power law + erosion threshold:
//  dh/dt = U - max(0, K Q^m S - psi)

const double DISCHARGE_EXPONENT = 0.5;

struct streamPowerParams {
	double K = 0.0; //erodibility K, jednostka m^(1 - 3m)
	double psi = 0.0; //erosion threshold [m/yr]
};

// step h by dt of equation erode
//hi = h[i] + U dt; if hi <= h[r] or cell is its own receiver (outlet, pit) doesn't erode
//he = (hi + psi dt + F h[r]) / (1 + F), F = K Q^m dt / L, L = distance to receiver
//he is kept if erosion rate K Q^m (he - h[r]) / L is above psi, otherwise cell only rises to hi
void erodeImplicit(const std::vector<int>& stack, const std::vector<int>& receiver, const std::vector<double>& length, const std::vector<double>& discharge, const std::vector<double>& uplift, const streamPowerParams& p, double dt, std::vector<double>& h);
