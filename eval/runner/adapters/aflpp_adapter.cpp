#include "aflpp_adapter.h"

#include "../../../src/common/utils.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <regex>
#include <string>
#include <unordered_map>

namespace fs = std::filesystem;

namespace fract::eval {
namespace {

std::unordered_map<std::string, std::string> read_fuzzer_stats(const fs::path& stats_path) {
    std::unordered_map<std::string, std::string> kv;
    std::ifstream in(stats_path);
    std::string line;
    while (std::getline(in, line)) {
        auto pos = line.find(':');
        if (pos == std::string::npos) continue;
        std::string k = common::trim(line.substr(0, pos));
        std::string v = common::trim(line.substr(pos + 1));
        kv[k] = v;
    }
    return kv;
}

long long parse_ll(const std::unordered_map<std::string, std::string>& kv,
                   const std::string& key,
                   long long def = 0) {
    auto it = kv.find(key);
    if (it == kv.end() || it->second.empty()) return def;
    try {
        return std::stoll(it->second);
    } catch (...) {
        return def;
    }
}

double parse_dbl(const std::unordered_map<std::string, std::string>& kv,
                 const std::string& key,
                 double def = 0.0) {
    auto it = kv.find(key);
    if (it == kv.end() || it->second.empty()) return def;
    try {
        return std::stod(it->second);
    } catch (...) {
        return def;
    }
}

} // namespace

std::vector<std::string> AflppAdapter::build_argv(const TrialSpec& spec) const {
    std::vector<std::string> argv = {
        "afl-fuzz",
        "-i", spec.seeds,
        "-o", (fs::path(spec.output_dir) / "afl_out").string(),
        "-m", spec.memory_limit.empty() ? "none" : spec.memory_limit,
        "-s", std::to_string(spec.seed),
        "-V", std::to_string(spec.timeout_seconds),
    };
    for (const auto& arg : spec.extra_args) {
        argv.push_back(arg);
    }
    argv.push_back("--");
    argv.push_back(spec.target);
    return argv;
}

std::vector<std::pair<std::string, std::string>> AflppAdapter::env_vars(const TrialSpec& spec) const {
    std::vector<std::pair<std::string, std::string>> env = {
        {"AFL_SKIP_CPUFREQ", "1"},
        {"AFL_I_DONT_CARE_ABOUT_MISSING_CRASHES", "1"},
        {"AFL_NO_UI", "1"},
        {"ASAN_OPTIONS", spec.asan_options.empty()
                             ? "abort_on_error=1:symbolize=0:detect_leaks=0"
                             : spec.asan_options},
    };
    if (spec.stop_on_crash) {
        env.emplace_back("AFL_BENCH_UNTIL_CRASH", "1");
    }
    return env;
}

void AflppAdapter::prepare_trial_dir(const TrialSpec& spec) const {
    fs::create_directories(spec.output_dir);
    // AFL++ requires -o directory not to contain stale state; afl_out is created fresh by afl-fuzz.
}

TrialSummary AflppAdapter::parse_result(const TrialSpec& spec,
                                        int exit_code,
                                        bool killed_by_runner,
                                        double wall_time_s) const {
    TrialSummary s;
    s.fuzzer = name();
    s.target = spec.target_name;
    s.trial_id = spec.trial_id;
    s.seed = spec.seed;
    s.cpu = spec.cpu;
    s.wall_time_s = wall_time_s;

    fs::path def_dir = fs::path(spec.output_dir) / "afl_out" / "default";
    auto stats = read_fuzzer_stats(def_dir / "fuzzer_stats");
    if (!stats.empty()) {
        s.total_execs = parse_ll(stats, "execs_done", 0);
        s.execs_per_sec = parse_dbl(stats, "execs_per_sec", 0.0);
        s.edges_found = parse_ll(stats, "edges_found", 0);
        s.crashes = static_cast<int>(parse_ll(stats, "saved_crashes", 0));
    }

    // Find earliest crash file in default/crashes/id:*
    fs::path crashes_dir = def_dir / "crashes";
    std::vector<fs::path> crash_files;
    if (fs::exists(crashes_dir) && fs::is_directory(crashes_dir)) {
        for (const auto& entry : fs::directory_iterator(crashes_dir)) {
            if (!entry.is_regular_file()) continue;
            std::string fn = entry.path().filename().string();
            if (fn.rfind("id:", 0) == 0) {
                crash_files.push_back(entry.path());
            }
        }
    }
    std::sort(crash_files.begin(), crash_files.end());

    if (!crash_files.empty()) {
        s.crash_path = crash_files.front().string();
        if (s.crashes < static_cast<int>(crash_files.size())) {
            s.crashes = static_cast<int>(crash_files.size());
        }
        std::smatch m;
        std::string bn = crash_files.front().filename().string();
        if (std::regex_search(bn, m, std::regex("time:([0-9]+)"))) {
            s.time_to_first_crash_s = std::stod(m[1].str()) / 1000.0;
        } else {
            s.time_to_first_crash_s = wall_time_s;
        }
        s.status = "crash";
    } else if (!stats.empty()) {
        s.status = "timeout";
    } else if (killed_by_runner) {
        s.status = "timeout";
    } else if (exit_code != 0) {
        s.status = "error";
    } else {
        s.status = "timeout";
    }
    return s;
}

std::vector<TimeSeriesSample> AflppAdapter::parse_timeseries(const TrialSpec& spec) const {
    std::vector<TimeSeriesSample> rows;
    fs::path plot_path = fs::path(spec.output_dir) / "afl_out" / "default" / "plot_data";
    std::ifstream in(plot_path);
    if (!in) return rows;

    std::string line;
    while (std::getline(in, line)) {
        line = common::trim(line);
        if (line.empty() || line[0] == '#') continue;
        auto cols = common::split(line, ',');
        // AFL++ 4.x plot_data has 13 columns:
        // 0:relative_time, 1:cycles_done, 2:cur_item, 3:corpus_count, 4:pending_total,
        // 5:pending_favs, 6:map_size, 7:saved_crashes, 8:saved_hangs, 9:max_depth,
        // 10:execs_per_sec, 11:total_execs, 12:edges_found
        if (cols.size() < 13) continue;
        try {
            TimeSeriesSample ts;
            ts.fuzzer = name();
            ts.target = spec.target_name;
            ts.trial_id = spec.trial_id;
            ts.time_s = std::stod(common::trim(cols[0]));
            ts.crashes = std::stoi(common::trim(cols[7]));
            ts.execs_per_sec = std::stod(common::trim(cols[10]));
            ts.total_execs = std::stoll(common::trim(cols[11]));
            ts.edges_found = std::stoll(common::trim(cols[12]));
            rows.push_back(ts);
        } catch (...) {
            continue;
        }
    }
    return rows;
}

} // namespace fract::eval
