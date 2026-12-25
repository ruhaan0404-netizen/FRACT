#include "aa_analyzer.h"
#include "runner.h"

#include <cstdlib>
#include <iostream>
#include <sstream>
#include <stdexcept>
#include <string>

namespace {

void print_usage(const char* prog) {
    std::cerr << "Usage:\n"
              << "  " << prog << " run --config <config.json>\n"
              << "  " << prog << " analyze-aa --csv <summary.csv> --out <aa_splits.csv> [--splits 1000] [--seed 1] [--timeout 60]\n"
              << "  " << prog << " compare --a <summary_a.csv> --b <summary_b.csv> [--timeout 60]\n";
}

} // namespace

int main(int argc, char** argv) {
    if (argc < 2) {
        print_usage(argv[0]);
        return 2;
    }

    std::ostringstream cmd;
    for (int i = 0; i < argc; ++i) {
        if (i) cmd << ' ';
        cmd << argv[i];
    }

    std::string subcmd = argv[1];
    try {
        if (subcmd == "run") {
            std::string config_path;
            for (int i = 2; i < argc; ++i) {
                std::string arg = argv[i];
                if (arg == "--config" && i + 1 < argc) {
                    config_path = argv[++i];
                } else {
                    print_usage(argv[0]);
                    return 2;
                }
            }
            if (config_path.empty()) {
                print_usage(argv[0]);
                return 2;
            }
            return fract::eval::run_experiment(config_path, cmd.str());
        } else if (subcmd == "analyze-aa") {
            std::string csv_path;
            std::string out_path;
            int splits = 1000;
            uint64_t seed = 1;
            double timeout = 60.0;
            for (int i = 2; i < argc; ++i) {
                std::string arg = argv[i];
                if (arg == "--csv" && i + 1 < argc) csv_path = argv[++i];
                else if (arg == "--out" && i + 1 < argc) out_path = argv[++i];
                else if (arg == "--splits" && i + 1 < argc) splits = std::stoi(argv[++i]);
                else if (arg == "--seed" && i + 1 < argc) seed = std::stoull(argv[++i]);
                else if (arg == "--timeout" && i + 1 < argc) timeout = std::stod(argv[++i]);
                else {
                    print_usage(argv[0]);
                    return 2;
                }
            }
            if (csv_path.empty() || out_path.empty()) {
                print_usage(argv[0]);
                return 2;
            }
            return fract::eval::run_aa_analysis(csv_path, out_path, splits, seed, timeout);
        } else if (subcmd == "compare") {
            std::string csv_a;
            std::string csv_b;
            double timeout = 60.0;
            for (int i = 2; i < argc; ++i) {
                std::string arg = argv[i];
                if (arg == "--a" && i + 1 < argc) csv_a = argv[++i];
                else if (arg == "--b" && i + 1 < argc) csv_b = argv[++i];
                else if (arg == "--timeout" && i + 1 < argc) timeout = std::stod(argv[++i]);
                else {
                    print_usage(argv[0]);
                    return 2;
                }
            }
            if (csv_a.empty() || csv_b.empty()) {
                print_usage(argv[0]);
                return 2;
            }
            return fract::eval::compare_summaries(csv_a, csv_b, timeout);
        } else {
            print_usage(argv[0]);
            return 2;
        }
    } catch (const std::exception& e) {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}
