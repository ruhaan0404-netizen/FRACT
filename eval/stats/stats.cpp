#include "stats.h"

#include <algorithm>
#include <cmath>
#include <random>
#include <stdexcept>
#include <utility>

namespace fract::stats {
namespace {

double quantile_sorted(const std::vector<double>& sorted, double p) {
    if (sorted.empty()) {
        throw std::invalid_argument("quantile_sorted requires non-empty input");
    }
    if (sorted.size() == 1) {
        return sorted[0];
    }
    double pos = p * static_cast<double>(sorted.size() - 1);
    size_t lo = static_cast<size_t>(std::floor(pos));
    size_t hi = static_cast<size_t>(std::ceil(pos));
    double frac = pos - static_cast<double>(lo);
    return sorted[lo] + frac * (sorted[hi] - sorted[lo]);
}

// Computes rank sum R1 (1-based average ranks for ties) for group A, plus tie-group sum (t^3 - t).
std::pair<double, double> rank_sum_and_ties(const std::vector<double>& a,
                                            const std::vector<double>& b) {
    struct Item {
        double val;
        int group; // 0 = A, 1 = B
    };
    std::vector<Item> all;
    all.reserve(a.size() + b.size());
    for (double x : a) all.push_back({x, 0});
    for (double y : b) all.push_back({y, 1});

    std::sort(all.begin(), all.end(), [](const Item& lhs, const Item& rhs) {
        return lhs.val < rhs.val;
    });

    double r1 = 0.0;
    double tie_sum = 0.0;
    const size_t n = all.size();
    size_t i = 0;
    while (i < n) {
        size_t j = i + 1;
        while (j < n && all[j].val == all[i].val) {
            ++j;
        }
        size_t k = j - i;
        // Average of 1-based ranks (i+1) .. j.
        double avg_rank = 0.5 * (static_cast<double>(i + 1) + static_cast<double>(j));
        for (size_t idx = i; idx < j; ++idx) {
            if (all[idx].group == 0) {
                r1 += avg_rank;
            }
        }
        if (k > 1) {
            double dk = static_cast<double>(k);
            tie_sum += dk * dk * dk - dk;
        }
        i = j;
    }
    return {r1, tie_sum};
}

} // namespace

double median(std::vector<double> values) {
    if (values.empty()) {
        throw std::invalid_argument("median requires non-empty input");
    }
    std::sort(values.begin(), values.end());
    return quantile_sorted(values, 0.5);
}

double iqr(std::vector<double> values) {
    if (values.empty()) {
        throw std::invalid_argument("iqr requires non-empty input");
    }
    std::sort(values.begin(), values.end());
    return quantile_sorted(values, 0.75) - quantile_sorted(values, 0.25);
}

MannWhitneyResult mann_whitney_u(std::vector<double> a, std::vector<double> b) {
    if (a.empty() || b.empty()) {
        throw std::invalid_argument("mann_whitney_u requires non-empty samples");
    }
    const double n1 = static_cast<double>(a.size());
    const double n2 = static_cast<double>(b.size());
    const double n = n1 + n2;

    auto [r1, tie_sum] = rank_sum_and_ties(a, b);
    const double u1 = r1 - 0.5 * n1 * (n1 + 1.0);
    const double u2 = n1 * n2 - u1;
    const double u = std::min(u1, u2);
    const double mu = 0.5 * n1 * n2;

    const double tie_corr = (n > 1.0) ? (tie_sum / (n * (n - 1.0))) : 0.0;
    const double var = (n1 * n2 / 12.0) * std::max(0.0, (n + 1.0) - tie_corr);
    const double sigma = std::sqrt(var);

    MannWhitneyResult res;
    res.u1 = u1;
    res.u2 = u2;
    if (sigma <= 0.0) {
        res.z = 0.0;
        res.p_value = 1.0;
        return res;
    }

    res.z = (u - mu) / sigma;
    res.p_value = std::erfc(std::abs(res.z) / std::sqrt(2.0));
    return res;
}

double vargha_delaney_a12(const std::vector<double>& a, const std::vector<double>& b) {
    if (a.empty() || b.empty()) {
        throw std::invalid_argument("vargha_delaney_a12 requires non-empty samples");
    }
    const double n1 = static_cast<double>(a.size());
    const double n2 = static_cast<double>(b.size());
    auto [r1, _] = rank_sum_and_ties(a, b);
    return ((r1 / n1) - 0.5 * (n1 + 1.0)) / n2;
}

BootstrapCI bootstrap_median_ci(std::vector<double> values,
                                int iterations,
                                double alpha,
                                uint64_t seed) {
    if (values.empty()) {
        throw std::invalid_argument("bootstrap_median_ci requires non-empty input");
    }
    if (iterations <= 0) {
        throw std::invalid_argument("bootstrap_median_ci requires iterations > 0");
    }
    if (alpha <= 0.0 || alpha >= 1.0) {
        throw std::invalid_argument("bootstrap_median_ci requires alpha in (0, 1)");
    }

    const double est = median(values);
    const size_t n = values.size();
    std::mt19937_64 rng(seed);
    std::uniform_int_distribution<size_t> dist(0, n - 1);

    std::vector<double> boot_medians;
    boot_medians.reserve(static_cast<size_t>(iterations));
    std::vector<double> sample(n);

    for (int it = 0; it < iterations; ++it) {
        for (size_t i = 0; i < n; ++i) {
            sample[i] = values[dist(rng)];
        }
        boot_medians.push_back(median(sample));
    }
    std::sort(boot_medians.begin(), boot_medians.end());

    BootstrapCI ci;
    ci.estimate = est;
    ci.low = quantile_sorted(boot_medians, 0.5 * alpha);
    ci.high = quantile_sorted(boot_medians, 1.0 - 0.5 * alpha);
    return ci;
}

} // namespace fract::stats
