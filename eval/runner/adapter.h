#pragma once

#include <string>
#include <utility>
#include <vector>

namespace fract::eval {

struct TrialSpec {
    std::string target;
    std::string target_name;
    std::string seeds;
    std::string output_dir;   // per-trial directory
    int trial_id = 0;
    int seed = 0;
    int cpu = 0;
    int timeout_seconds = 0;
    bool stop_on_crash = true;
    std::string memory_limit = "none";
    std::string asan_options = "abort_on_error=1:symbolize=0:detect_leaks=0";
    std::vector<std::string> extra_args;
};

struct TrialSummary {
    std::string fuzzer;
    std::string target;
    int trial_id = 0;
    int seed = 0;
    int cpu = 0;
    double wall_time_s = 0.0;
    double execs_per_sec = 0.0;
    double time_to_first_crash_s = -1.0; // -1 means censored / not found
    long long edges_found = 0;
    long long total_execs = 0;
    int crashes = 0;
    std::string status;     // crash | timeout | error
    std::string crash_path; // empty if no crash saved
};

struct TimeSeriesSample {
    std::string fuzzer;
    std::string target;
    int trial_id = 0;
    double time_s = 0.0;
    long long edges_found = 0;
    long long total_execs = 0;
    double execs_per_sec = 0.0;
    int crashes = 0;
};

class FuzzerAdapter {
public:
    virtual ~FuzzerAdapter() = default;
    virtual std::string name() const = 0;
    virtual std::vector<std::string> build_argv(const TrialSpec& spec) const = 0;
    virtual std::vector<std::pair<std::string, std::string>> env_vars(const TrialSpec& spec) const = 0;
    virtual void prepare_trial_dir(const TrialSpec& spec) const = 0;
    virtual TrialSummary parse_result(const TrialSpec& spec,
                                      int exit_code,
                                      bool killed_by_runner,
                                      double wall_time_s) const = 0;
    virtual std::vector<TimeSeriesSample> parse_timeseries(const TrialSpec& spec) const = 0;
};

} // namespace fract::eval
