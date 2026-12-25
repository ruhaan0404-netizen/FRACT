#include "runner.h"

#include "../../src/common/utils.h"
#include "adapter.h"
#include "adapters/aflpp_adapter.h"
#include "adapters/libfuzzer_adapter.h"

#include <nlohmann/json.hpp>

#include <chrono>
#include <csignal>
#include <cstdlib>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sched.h>
#include <stdexcept>
#include <sys/resource.h>
#include <sys/wait.h>
#include <thread>
#include <unistd.h>

namespace fs = std::filesystem;
using json = nlohmann::json;
using Clock = std::chrono::steady_clock;

namespace fract::eval {
namespace {

std::unique_ptr<FuzzerAdapter> make_adapter(const std::string& fuzzer) {
    if (fuzzer == "aflpp") return std::make_unique<AflppAdapter>();
    if (fuzzer == "libfuzzer") return std::make_unique<LibfuzzerAdapter>();
    throw std::invalid_argument("Unsupported fuzzer: '" + fuzzer + "' (expected 'aflpp' or 'libfuzzer')");
}

size_t count_regular_files(const fs::path& dir) {
    size_t count = 0;
    for (const auto& e : fs::directory_iterator(dir)) {
        if (e.is_regular_file()) ++count;
    }
    return count;
}

struct ExecOutcome {
    int exit_code = -1;
    bool killed_by_runner = false;
    double wall_time_s = 0.0;
};

ExecOutcome launch_trial_process(const std::vector<std::string>& argv,
                                 const std::vector<std::pair<std::string, std::string>>& env,
                                 int cpu,
                                 int timeout_seconds,
                                 const fs::path& log_path) {
    auto start = Clock::now();
    pid_t pid = fork();
    if (pid < 0) {
        throw std::runtime_error(std::string("fork() failed: ") + std::strerror(errno));
    }

    if (pid == 0) {
        // Put child in its own process group so timeout kills all descendants.
        setpgid(0, 0);

        // Pin child to the requested CPU core.
        cpu_set_t set;
        CPU_ZERO(&set);
        CPU_SET(cpu, &set);
        if (sched_setaffinity(0, sizeof(set), &set) != 0) {
            std::perror("sched_setaffinity");
            _exit(126);
        }

        // Disable huge core dump files during fuzzing.
        struct rlimit rl{};
        rl.rlim_cur = 0;
        rl.rlim_max = 0;
        setrlimit(RLIMIT_CORE, &rl);

        int devnull = open("/dev/null", O_RDONLY);
        if (devnull >= 0) {
            dup2(devnull, STDIN_FILENO);
            if (devnull > STDERR_FILENO) close(devnull);
        }

        int logfd = open(log_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (logfd < 0) {
            std::perror("open fuzzer.log");
            _exit(126);
        }
        dup2(logfd, STDOUT_FILENO);
        dup2(logfd, STDERR_FILENO);
        if (logfd > STDERR_FILENO) close(logfd);

        for (const auto& [k, v] : env) {
            setenv(k.c_str(), v.c_str(), 1);
        }

        std::vector<char*> c_argv;
        c_argv.reserve(argv.size() + 1);
        for (const auto& s : argv) {
            c_argv.push_back(const_cast<char*>(s.c_str()));
        }
        c_argv.push_back(nullptr);

        execvp(c_argv[0], c_argv.data());
        std::perror("execvp");
        _exit(127);
    }

    // Parent: ensure pgid is set in case child hasn't called setpgid yet.
    setpgid(pid, pid);

    const double hard_limit = static_cast<double>(timeout_seconds) + 5.0;
    int status = 0;
    bool killed = false;

    while (true) {
        pid_t w = waitpid(pid, &status, WNOHANG);
        if (w == pid) break;
        if (w < 0) {
            if (errno == EINTR) continue;
            break;
        }
        double elapsed = std::chrono::duration<double>(Clock::now() - start).count();
        if (elapsed >= hard_limit) {
            killed = true;
            kill(-pid, SIGTERM);
            std::this_thread::sleep_for(std::chrono::milliseconds(500));
            if (waitpid(pid, &status, WNOHANG) == 0) {
                kill(-pid, SIGKILL);
                waitpid(pid, &status, 0);
            }
            break;
        }
        int poll_ms = (elapsed < 1.0) ? 2 : 25;
        std::this_thread::sleep_for(std::chrono::milliseconds(poll_ms));
    }

    double wall = std::chrono::duration<double>(Clock::now() - start).count();
    ExecOutcome out;
    out.wall_time_s = wall;
    out.killed_by_runner = killed;
    if (WIFEXITED(status)) {
        out.exit_code = WEXITSTATUS(status);
    } else if (WIFSIGNALED(status)) {
        out.exit_code = 128 + WTERMSIG(status);
    }
    return out;
}

} // namespace

RunnerConfig load_and_validate_config(const std::string& config_path) {
    if (!fs::exists(config_path)) {
        throw std::invalid_argument("Config file does not exist: " + config_path);
    }
    std::ifstream in(config_path);
    json j;
    in >> j;

    RunnerConfig cfg;
    cfg.name = j.value("name", fs::path(config_path).stem().string());
    cfg.target = j.at("target").get<std::string>();
    cfg.target_name = j.value("target_name", fs::path(cfg.target).filename().string());
    cfg.fuzzer = j.at("fuzzer").get<std::string>();
    cfg.seeds = j.at("seeds").get<std::string>();
    cfg.output_dir = j.at("output_dir").get<std::string>();
    cfg.timeout_seconds = j.at("timeout_seconds").get<int>();
    cfg.trials = j.at("trials").get<int>();
    cfg.seed_base = j.value("seed_base", 1);
    cfg.stop_on_crash = j.value("stop_on_crash", true);
    cfg.cpus = j.at("cpus").get<std::vector<int>>();

    if (cfg.fuzzer == "aflpp" && j.contains("aflpp")) {
        const auto& a = j.at("aflpp");
        cfg.memory_limit = a.value("memory_limit", std::string("none"));
        cfg.stop_on_crash = a.value("bench_until_crash", cfg.stop_on_crash);
        cfg.asan_options = a.value("asan_options", cfg.asan_options);
        if (a.contains("extra_args")) {
            cfg.extra_args = a.at("extra_args").get<std::vector<std::string>>();
        }
    } else if (cfg.fuzzer == "libfuzzer" && j.contains("libfuzzer")) {
        const auto& l = j.at("libfuzzer");
        if (l.contains("extra_args")) {
            cfg.extra_args = l.at("extra_args").get<std::vector<std::string>>();
        }
    }

    // Rule 3: strict parameter bounds & target check.
    if (cfg.fuzzer != "aflpp" && cfg.fuzzer != "libfuzzer") {
        throw std::invalid_argument("Unsupported fuzzer: " + cfg.fuzzer);
    }
    if (!fs::exists(cfg.target) || access(cfg.target.c_str(), X_OK) != 0) {
        throw std::invalid_argument("Target binary missing or not executable: " + cfg.target);
    }
    if (cfg.timeout_seconds <= 0) {
        throw std::invalid_argument("timeout_seconds must be > 0");
    }
    if (cfg.trials <= 0) {
        throw std::invalid_argument("trials must be > 0");
    }

    // Rule 1: non-empty seed directory.
    if (!fs::exists(cfg.seeds) || !fs::is_directory(cfg.seeds)) {
        throw std::invalid_argument("Seed directory does not exist: " + cfg.seeds);
    }
    if (count_regular_files(cfg.seeds) == 0) {
        throw std::invalid_argument("Seed directory is empty (Rule 1 violation): " + cfg.seeds);
    }

    // Rule 2: valid CPUs & fresh per-trial directories (no corpus reuse).
    if (cfg.cpus.empty()) {
        throw std::invalid_argument("cpus list must be non-empty");
    }
    long nprocs = sysconf(_SC_NPROCESSORS_ONLN);
    for (int c : cfg.cpus) {
        if (c < 0 || c >= nprocs) {
            throw std::invalid_argument("Invalid CPU id " + std::to_string(c) +
                                        " (online CPUs: 0.." + std::to_string(nprocs - 1) + ")");
        }
    }
    for (int t = 0; t < cfg.trials; ++t) {
        fs::path tdir = fs::path(cfg.output_dir) / ("trial_" + std::to_string(t + 1));
        if (fs::exists(tdir) && fs::is_directory(tdir) && !fs::is_empty(tdir)) {
            throw std::invalid_argument("Trial output directory already exists and is non-empty (Rule 2 violation): " +
                                        tdir.string());
        }
    }

    return cfg;
}

int run_experiment(const std::string& config_path, const std::string& cmdline) {
    RunnerConfig cfg = load_and_validate_config(config_path);
    auto adapter = make_adapter(cfg.fuzzer);

    fs::create_directories(cfg.output_dir);

    // Write run metadata before starting trials.
    {
        std::ifstream cfg_in(config_path);
        json raw_cfg;
        cfg_in >> raw_cfg;
        json meta = {
            {"name", cfg.name},
            {"config_path", config_path},
            {"config", raw_cfg},
            {"hostname", common::get_hostname()},
            {"online_cpus", sysconf(_SC_NPROCESSORS_ONLN)},
            {"timestamp_utc", common::iso8601_utc_now()},
            {"git_commit", common::get_git_commit()},
            {"cmdline", cmdline},
        };
        std::ofstream meta_out(fs::path(cfg.output_dir) / "metadata.json");
        meta_out << meta.dump(2) << "\n";
    }

    std::ofstream summary_out(fs::path(cfg.output_dir) / "summary.csv");
    summary_out << "fuzzer,target,trial,seed,cpu,wall_time_s,execs_per_sec,time_to_first_crash_s,edges_found,total_execs,crashes,status,crash_path\n";

    std::ofstream ts_out(fs::path(cfg.output_dir) / "timeseries.csv");
    ts_out << "fuzzer,target,trial,time_s,edges_found,total_execs,execs_per_sec,crashes\n";

    for (int t = 0; t < cfg.trials; ++t) {
        TrialSpec spec;
        spec.target = fs::absolute(cfg.target).string();
        spec.target_name = cfg.target_name;
        spec.seeds = fs::absolute(cfg.seeds).string();
        spec.output_dir = fs::absolute(fs::path(cfg.output_dir) / ("trial_" + std::to_string(t + 1))).string();
        spec.trial_id = t + 1;
        spec.seed = cfg.seed_base + t;
        spec.cpu = cfg.cpus[static_cast<size_t>(t) % cfg.cpus.size()];
        spec.timeout_seconds = cfg.timeout_seconds;
        spec.stop_on_crash = cfg.stop_on_crash;
        spec.memory_limit = cfg.memory_limit;
        spec.asan_options = cfg.asan_options;
        spec.extra_args = cfg.extra_args;

        adapter->prepare_trial_dir(spec);
        auto argv = adapter->build_argv(spec);
        auto env = adapter->env_vars(spec);
        fs::path log_path = fs::path(spec.output_dir) / "fuzzer.log";

        std::cout << "[" << cfg.name << "] trial " << spec.trial_id << "/" << cfg.trials
                  << " (fuzzer=" << cfg.fuzzer << ", seed=" << spec.seed
                  << ", cpu=" << spec.cpu << ")...\n" << std::flush;

        ExecOutcome exec = launch_trial_process(argv, env, spec.cpu, spec.timeout_seconds, log_path);
        TrialSummary s = adapter->parse_result(spec, exec.exit_code, exec.killed_by_runner, exec.wall_time_s);

        summary_out << common::csv_escape(s.fuzzer) << ","
                    << common::csv_escape(s.target) << ","
                    << s.trial_id << ","
                    << s.seed << ","
                    << s.cpu << ","
                    << std::fixed << std::setprecision(4) << s.wall_time_s << ","
                    << std::fixed << std::setprecision(2) << s.execs_per_sec << ","
                    << std::fixed << std::setprecision(4) << s.time_to_first_crash_s << ","
                    << s.edges_found << ","
                    << s.total_execs << ","
                    << s.crashes << ","
                    << common::csv_escape(s.status) << ","
                    << common::csv_escape(s.crash_path) << "\n";
        summary_out.flush();

        for (const auto& pt : adapter->parse_timeseries(spec)) {
            ts_out << common::csv_escape(pt.fuzzer) << ","
                   << common::csv_escape(pt.target) << ","
                   << pt.trial_id << ","
                   << std::fixed << std::setprecision(4) << pt.time_s << ","
                   << pt.edges_found << ","
                   << pt.total_execs << ","
                   << std::fixed << std::setprecision(2) << pt.execs_per_sec << ","
                   << pt.crashes << "\n";
        }
        ts_out.flush();

        std::cout << "  -> status=" << s.status
                  << ", ttc=" << std::fixed << std::setprecision(3) << s.time_to_first_crash_s << "s"
                  << ", edges=" << s.edges_found
                  << ", execs=" << s.total_execs << "\n";
    }

    return 0;
}

} // namespace fract::eval
