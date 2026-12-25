#include "libfuzzer_adapter.h"

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <regex>
#include <string>

namespace fs = std::filesystem;

namespace fract::eval {

std::vector<std::string> LibfuzzerAdapter::build_argv(const TrialSpec& spec) const {
    fs::path corpus_dir = fs::path(spec.output_dir) / "corpus";
    std::string artifact_prefix = (fs::path(spec.output_dir) / "artifacts/").string();

    std::vector<std::string> argv = {
        spec.target,
        "-seed=" + std::to_string(spec.seed),
        "-max_total_time=" + std::to_string(spec.timeout_seconds),
        "-artifact_prefix=" + artifact_prefix,
        "-print_final_stats=1",
    };
    for (const auto& arg : spec.extra_args) {
        argv.push_back(arg);
    }
    argv.push_back(corpus_dir.string());
    argv.push_back(spec.seeds);
    return argv;
}

std::vector<std::pair<std::string, std::string>> LibfuzzerAdapter::env_vars(const TrialSpec& /*spec*/) const {
    return {{"ASAN_OPTIONS", "symbolize=0:detect_leaks=0"}};
}

void LibfuzzerAdapter::prepare_trial_dir(const TrialSpec& spec) const {
    fs::create_directories(fs::path(spec.output_dir) / "corpus");
    fs::create_directories(fs::path(spec.output_dir) / "artifacts");
}

TrialSummary LibfuzzerAdapter::parse_result(const TrialSpec& spec,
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

    fs::path log_path = fs::path(spec.output_dir) / "fuzzer.log";
    std::ifstream in(log_path);
    std::string line;

    std::regex re_iter(R"(^#([0-9]+)\s+\S+.*?\bcov:\s*([0-9]+).*?\bexec/s:\s*([0-9]+))");
    std::regex re_exec_units(R"(^stat::number_of_executed_units:\s*([0-9]+))");
    std::regex re_avg_eps(R"(^stat::average_exec_per_sec:\s*([0-9]+))");
    std::regex re_artifact(R"(Test unit written to\s+(\S+))");

    bool saw_asan_or_crash = false;
    while (std::getline(in, line)) {
        std::smatch m;
        if (std::regex_search(line, m, re_iter)) {
            s.total_execs = std::stoll(m[1].str());
            s.edges_found = std::stoll(m[2].str());
            double eps = std::stod(m[3].str());
            if (eps > 0.0) s.execs_per_sec = eps;
        } else if (std::regex_search(line, m, re_exec_units)) {
            s.total_execs = std::stoll(m[1].str());
        } else if (std::regex_search(line, m, re_avg_eps)) {
            double eps = std::stod(m[1].str());
            if (eps > 0.0) s.execs_per_sec = eps;
        } else if (std::regex_search(line, m, re_artifact)) {
            s.crash_path = m[1].str();
            saw_asan_or_crash = true;
        } else if (line.find("ERROR: AddressSanitizer:") != std::string::npos ||
                   line.find("ERROR: libFuzzer:") != std::string::npos) {
            saw_asan_or_crash = true;
        }
    }

    if (s.execs_per_sec <= 0.0 && s.total_execs > 0 && wall_time_s > 0.0) {
        s.execs_per_sec = static_cast<double>(s.total_execs) / wall_time_s;
    }

    // Also inspect artifacts directory directly in case log line was truncated.
    fs::path art_dir = fs::path(spec.output_dir) / "artifacts";
    if (fs::exists(art_dir) && fs::is_directory(art_dir)) {
        for (const auto& entry : fs::directory_iterator(art_dir)) {
            if (entry.is_regular_file()) {
                saw_asan_or_crash = true;
                if (s.crash_path.empty()) s.crash_path = entry.path().string();
                break;
            }
        }
    }

    if (saw_asan_or_crash) {
        s.crashes = 1;
        s.time_to_first_crash_s = wall_time_s;
        s.status = "crash";
    } else if (killed_by_runner || exit_code == 0) {
        s.crashes = 0;
        s.time_to_first_crash_s = -1.0;
        s.status = "timeout";
    } else {
        s.crashes = 0;
        s.time_to_first_crash_s = -1.0;
        s.status = "error";
    }
    return s;
}

std::vector<TimeSeriesSample> LibfuzzerAdapter::parse_timeseries(const TrialSpec& spec) const {
    // libFuzzer does not emit wall-clock timestamps on #N lines in standard output;
    // record milestone coverage/exec events with linearly interpolated time if needed,
    // or pulse events where exec/s > 0. For v1 we emit each NEW/DONE/pulse milestone
    // using wall-clock approximation from total_execs / final_execs when available.
    std::vector<TimeSeriesSample> rows;
    fs::path log_path = fs::path(spec.output_dir) / "fuzzer.log";
    std::ifstream in(log_path);
    if (!in) return rows;

    std::regex re_iter(R"(^#([0-9]+)\s+(\S+).*?\bcov:\s*([0-9]+).*?\bexec/s:\s*([0-9]+))");
    struct RawPt { long long execs; long long cov; double eps; bool is_done; };
    std::vector<RawPt> pts;
    std::string line;
    long long max_execs = 0;
    while (std::getline(in, line)) {
        std::smatch m;
        if (std::regex_search(line, m, re_iter)) {
            long long ex = std::stoll(m[1].str());
            std::string tag = m[2].str();
            long long cov = std::stoll(m[3].str());
            double eps = std::stod(m[4].str());
            max_execs = std::max(max_execs, ex);
            if (tag == "NEW" || tag == "pulse" || tag == "DONE" || tag == "INITED") {
                pts.push_back({ex, cov, eps, tag == "DONE"});
            }
        }
    }
    double denom = (max_execs > 0) ? static_cast<double>(max_execs) : 1.0;
    for (const auto& p : pts) {
        TimeSeriesSample ts;
        ts.fuzzer = name();
        ts.target = spec.target_name;
        ts.trial_id = spec.trial_id;
        ts.time_s = (static_cast<double>(p.execs) / denom) * static_cast<double>(spec.timeout_seconds);
        ts.edges_found = p.cov;
        ts.total_execs = p.execs;
        ts.execs_per_sec = p.eps;
        ts.crashes = 0;
        rows.push_back(ts);
    }
    return rows;
}

} // namespace fract::eval
