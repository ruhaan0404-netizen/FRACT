#include "aa_analyzer.h"

#include "../../src/common/utils.h"
#include "../stats/stats.h"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <numeric>
#include <random>
#include <stdexcept>
#include <vector>

namespace fract::eval {
namespace {

struct ParsedSummary {
    std::string fuzzer;
    std::string target;
    std::vector<double> ttc;
    std::vector<double> edges;
    int crashes = 0;
    int total = 0;
};

ParsedSummary load_summary_csv(const std::string& path, double censored_value) {
    std::ifstream in(path);
    if (!in) {
        throw std::invalid_argument("Failed to open summary CSV: " + path);
    }
    std::string header;
    if (!std::getline(in, header)) {
        throw std::invalid_argument("Empty summary CSV: " + path);
    }

    ParsedSummary out;
    std::string line;
    while (std::getline(in, line)) {
        line = common::trim(line);
        if (line.empty()) continue;
        auto cols = common::split(line, ',');
        // fuzzer,target,trial,seed,cpu,wall_time_s,execs_per_sec,time_to_first_crash_s,edges_found,total_execs,crashes,status,crash_path
        if (cols.size() < 12) continue;
        if (out.fuzzer.empty()) out.fuzzer = cols[0];
        if (out.target.empty()) out.target = cols[1];

        double ttc = std::stod(cols[7]);
        double edges = std::stod(cols[8]);
        std::string status = cols[11];
        if (status == "crash" && ttc >= 0.0) {
            out.ttc.push_back(ttc);
            ++out.crashes;
        } else {
            out.ttc.push_back(censored_value);
        }
        out.edges.push_back(edges);
        ++out.total;
    }
    if (out.total == 0) {
        throw std::invalid_argument("No trial rows found in: " + path);
    }
    return out;
}

} // namespace

int run_aa_analysis(const std::string& summary_csv,
                    const std::string& out_csv,
                    int splits,
                    uint64_t seed,
                    double censored_value) {
    if (splits <= 0) {
        throw std::invalid_argument("splits must be > 0");
    }
    ParsedSummary data = load_summary_csv(summary_csv, censored_value);
    if (data.ttc.size() < 4) {
        throw std::invalid_argument("Need at least 4 trials for A/A splitting");
    }

    const size_t n = data.ttc.size();
    const size_t half = n / 2;
    std::vector<size_t> idx(n);
    std::iota(idx.begin(), idx.end(), 0);
    std::mt19937_64 rng(seed);

    std::ofstream out(out_csv);
    if (!out) {
        throw std::runtime_error("Cannot open output CSV: " + out_csv);
    }
    out << "split,median_a,iqr_a,median_b,iqr_b,u1,u2,z,p_value,a12,significant_005\n";

    int sig_count = 0;
    double sum_a12 = 0.0;
    for (int s = 0; s < splits; ++s) {
        std::shuffle(idx.begin(), idx.end(), rng);
        std::vector<double> a;
        std::vector<double> b;
        a.reserve(half);
        b.reserve(n - half);
        for (size_t i = 0; i < half; ++i) a.push_back(data.ttc[idx[i]]);
        for (size_t i = half; i < n; ++i) b.push_back(data.ttc[idx[i]]);

        double med_a = stats::median(a);
        double iqr_a = stats::iqr(a);
        double med_b = stats::median(b);
        double iqr_b = stats::iqr(b);
        auto mw = stats::mann_whitney_u(a, b);
        double a12 = stats::vargha_delaney_a12(a, b);
        int sig = (mw.p_value < 0.05) ? 1 : 0;
        sig_count += sig;
        sum_a12 += a12;

        out << (s + 1) << ","
            << std::fixed << std::setprecision(4) << med_a << ","
            << iqr_a << "," << med_b << "," << iqr_b << ","
            << std::setprecision(2) << mw.u1 << "," << mw.u2 << ","
            << std::setprecision(6) << mw.z << "," << mw.p_value << ","
            << a12 << "," << sig << "\n";

        if (s == 0) {
            std::cout << "Example split #1: groupA median=" << std::setprecision(4) << med_a
                      << "s (IQR=" << iqr_a << "s), groupB median=" << med_b
                      << "s (IQR=" << iqr_b << "s), p=" << std::setprecision(4) << mw.p_value
                      << ", A12=" << a12 << "\n";
        }
    }

    double fp_rate = static_cast<double>(sig_count) / static_cast<double>(splits);
    std::cout << "A/A summary (" << data.fuzzer << " on " << data.target
              << ", N=" << n << ", crashes=" << data.crashes << "/" << data.total
              << ", splits=" << splits << "): p < 0.05 in " << sig_count << "/" << splits
              << " (" << std::fixed << std::setprecision(2) << (fp_rate * 100.0)
              << "%), mean A12=" << std::setprecision(4) << (sum_a12 / splits) << "\n";
    return 0;
}

int compare_summaries(const std::string& csv_a,
                      const std::string& csv_b,
                      double censored_value) {
    ParsedSummary a = load_summary_csv(csv_a, censored_value);
    ParsedSummary b = load_summary_csv(csv_b, censored_value);

    double med_a = stats::median(a.ttc);
    double iqr_a = stats::iqr(a.ttc);
    double edge_a = stats::median(a.edges);

    double med_b = stats::median(b.ttc);
    double iqr_b = stats::iqr(b.ttc);
    double edge_b = stats::median(b.edges);

    auto mw = stats::mann_whitney_u(a.ttc, b.ttc);
    double a12 = stats::vargha_delaney_a12(a.ttc, b.ttc);

    auto pre_a = (a.crashes * 2 > a.total) ? "" : ">=";
    auto pre_b = (b.crashes * 2 > b.total) ? "" : ">=";

    std::cout << "Target: " << a.target << "\n"
              << "  A (" << a.fuzzer << "): " << a.crashes << "/" << a.total
              << " crashes, median_ttc=" << pre_a << std::fixed << std::setprecision(3) << med_a
              << "s (IQR=" << iqr_a << "s), median_edges=" << std::setprecision(0) << edge_a << "\n"
              << "  B (" << b.fuzzer << "): " << b.crashes << "/" << b.total
              << " crashes, median_ttc=" << pre_b << std::fixed << std::setprecision(3) << med_b
              << "s (IQR=" << iqr_b << "s), median_edges=" << std::setprecision(0) << edge_b << "\n"
              << "  Mann-Whitney p=" << std::setprecision(4) << mw.p_value
              << ", A12(A vs B)=" << std::setprecision(4) << a12 << "\n";
    return 0;
}

} // namespace fract::eval
