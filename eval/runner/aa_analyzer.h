#pragma once

#include <cstdint>
#include <string>

namespace fract::eval {

int run_aa_analysis(const std::string& summary_csv,
                    const std::string& out_csv,
                    int splits,
                    uint64_t seed,
                    double censored_value);

int compare_summaries(const std::string& csv_a,
                      const std::string& csv_b,
                      double censored_value);

} // namespace fract::eval
