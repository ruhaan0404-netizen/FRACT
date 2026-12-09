// fuzzer_cov.cpp - black-box ("basic") and coverage-guided ("guided") fuzzers on the same target.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <string>
#include "cov_target.h"
#include "mutators.h"

using Clock = std::chrono::steady_clock;

// Max number of mutations stacked on one candidate.
constexpr int BASIC_MAX_STACK  = 8;  
constexpr int GUIDED_MAX_STACK = 3;

// Deterministic secret so runs are comparable: 0x41, 0x4E, 0x5B, ...
static Bytes make_secret(size_t n) {
    Bytes s(n);
    for (size_t i = 0; i < n; i++) s[i] = (uint8_t)(0x41 + 13 * i);
    return s;
}

static void run_trial(bool guided, size_t n, int trial, double timeout, Rng& rng) {
    const char* mode = guided ? "guided" : "basic";
    const Bytes secret = make_secret(n);
    const Bytes seed = {0x00};

    CovMap cov(n + 1);                 // coverage of the current run
    CovMap seen(n + 1, 0);             // union of coverage over all runs so far
    std::vector<Bytes> corpus = {seed};

    // Run the seed once so its coverage counts as already known.
    run_target(seed, secret, cov);
    for (size_t i = 0; i < cov.size(); i++) seen[i] |= cov[i];

    auto start = Clock::now();
    auto elapsed = [&] {
        return std::chrono::duration<double>(Clock::now() - start).count();
    };

    uint64_t iters = 0;
    size_t max_depth = 0;
    printf("D,%s,%zu,%d,0,0,0.0000\n", mode, n, trial);

    while (true) {
        // 1. Choose a parent: guided picks any corpus entry, basic always uses the seed.
        const Bytes& parent = guided ? corpus[rng() % corpus.size()] : seed;
        // 2. Mutate it and run the instrumented target.
        Bytes cand = mutate(parent, rng, guided ? GUIDED_MAX_STACK : BASIC_MAX_STACK);
        std::fill(cov.begin(), cov.end(), 0);
        size_t depth = run_target(cand, secret, cov);
        iters++;

        // 3. Coverage feedback: only the guided fuzzer acts on it.
        if (guided) {
            bool is_new = false;
            for (size_t i = 0; i < cov.size(); i++)
                if (cov[i] && !seen[i]) { seen[i] = 1; is_new = true; }
            if (is_new) corpus.push_back(cand);   // keep inputs that reach new code
        }

        // 4. Measurement (both modes; it never influences what either fuzzer does).
        if (depth > max_depth) {
            double t = elapsed();
            for (size_t d = max_depth + 1; d <= depth; d++)
                printf("D,%s,%zu,%d,%zu,%llu,%.4f\n", mode, n, trial, d,
                       (unsigned long long)iters, t);
            max_depth = depth;
        }
        if (depth == n) break;                                        // fully solved
        if ((iters & 0xFFFFF) == 0 && elapsed() > timeout) break;     // timed out
    }
    printf("T,%s,%zu,%d,%zu,%llu,%.4f\n", mode, n, trial, max_depth,
           (unsigned long long)iters, elapsed());
    fflush(stdout);
}

int main(int argc, char** argv) {
    if (argc < 5) {
        fprintf(stderr,
                "Invalid command line arguments.\n"
                "usage: %s <basic|guided> <trials> <timeout_sec> <n_conditions>...\n",
                argv[0]);
        return 2;
    }
    std::string mode = argv[1];
    if (mode != "basic" && mode != "guided") {
        fprintf(stderr, "mode must be 'basic' or 'guided'\n");
        return 2;
    }
    bool guided = (mode == "guided");
    int trials = atoi(argv[2]);
    double timeout = atof(argv[3]);

    Rng rng(std::random_device{}());
    printf("kind,mode,n_conditions,trial,depth,iterations,seconds\n");

    for (int a = 4; a < argc; a++) {
        int n = atoi(argv[a]);
        if (n < 1 || (size_t)n > MAX_LEN) {
            fprintf(stderr, "n_conditions must be between 1 and %zu\n", MAX_LEN);
            return 2;
        }
        for (int t = 0; t < trials; t++) run_trial(guided, (size_t)n, t, timeout, rng);
    }
    return 0;
}