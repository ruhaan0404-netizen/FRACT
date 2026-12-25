#pragma once

#include "../adapter.h"

namespace fract::eval {

class LibfuzzerAdapter : public FuzzerAdapter {
public:
    std::string name() const override { return "libfuzzer"; }
    std::vector<std::string> build_argv(const TrialSpec& spec) const override;
    std::vector<std::pair<std::string, std::string>> env_vars(const TrialSpec& spec) const override;
    void prepare_trial_dir(const TrialSpec& spec) const override;
    TrialSummary parse_result(const TrialSpec& spec,
                              int exit_code,
                              bool killed_by_runner,
                              double wall_time_s) const override;
    std::vector<TimeSeriesSample> parse_timeseries(const TrialSpec& spec) const override;
};

} // namespace fract::eval
