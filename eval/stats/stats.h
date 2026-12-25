#pragma once

#include <cstdint>
#include <vector>

namespace fract::stats {

// Computes the sample median. Throws std::invalid_argument on empty input.
double median(std::vector<double> values);

// Computes interquartile range (Q3 - Q1) using linear interpolation (R/NumPy Type 7:
// index = p * (n - 1), interpolating between floor(index) and ceil(index)).
// Returns 0.0 for n == 1. Throws std::invalid_argument on empty input.
double iqr(std::vector<double> values);

struct MannWhitneyResult {
    double u1 = 0.0;
    double u2 = 0.0;
    double z = 0.0;
    double p_value = 1.0; // two-sided normal approximation with tie correction
};

// Two-sided Mann-Whitney U test with average-rank tie handling, tie correction,
// and normal approximation via std::erfc. If sigma == 0 (e.g., all values tied),
// returns z = 0.0 and p_value = 1.0. Throws std::invalid_argument if either input is empty.
MannWhitneyResult mann_whitney_u(std::vector<double> a, std::vector<double> b);

// Vargha-Delaney A12 effect size: P(a > b) + 0.5 * P(a == b).
// Throws std::invalid_argument if either input is empty.
double vargha_delaney_a12(const std::vector<double>& a, const std::vector<double>& b);

struct BootstrapCI {
    double low = 0.0;
    double high = 0.0;
    double estimate = 0.0;
};

// Non-parametric percentile bootstrap confidence interval for the median.
// Throws std::invalid_argument if values is empty, iterations <= 0, or alpha not in (0, 1).
BootstrapCI bootstrap_median_ci(std::vector<double> values,
                                int iterations = 10000,
                                double alpha = 0.05,
                                uint64_t seed = 1);

} // namespace fract::stats
