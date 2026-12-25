#pragma once

#include <string>
#include <vector>

namespace fract::eval {

struct RunnerConfig {
    std::string name;
    std::string target;
    std::string target_name;
    std::string fuzzer;
    std::string seeds;
    std::string output_dir;
    int timeout_seconds = 0;
    int trials = 0;
    int seed_base = 1;
    bool stop_on_crash = true;
    std::vector<int> cpus;
    std::string memory_limit = "none";
    std::string asan_options = "abort_on_error=1:symbolize=0:detect_leaks=0";
    std::vector<std::string> extra_args;
};

RunnerConfig load_and_validate_config(const std::string& config_path);
int run_experiment(const std::string& config_path, const std::string& cmdline);

} // namespace fract::eval
