#!/usr/bin/env bash
# Builds fuzzer_cov and runs the Task 3 comparison. Output: results_cov.csv
# Expected time: about 1-2 min for guided, about 6-7 min for basic (most trials time out).
set -e

g++ -O2 -std=c++17 -Wall fuzzer_cov.cpp -o fuzzer_cov

# Coverage-guided: 10 trials per N, 60 s timeout, N from 1 to 32.
./fuzzer_cov guided 10 60 1 2 3 4 6 8 12 16 32 | tee results_cov.csv

# Basic: only N = 1..4 (anything longer just times out). Strip the duplicate header line.
./fuzzer_cov basic 10 20 1 2 3 4 | tail -n +2 | tee -a results_cov.csv

python3 plot.py results_cov.csv