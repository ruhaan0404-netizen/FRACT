// cov_target.h - a target with N sequential conditions, instrumented to report coverage.
#pragma once
#include <cstddef>
#include <cstdint>
#include <vector>
#include "mutators.h"  // for Bytes

// Coverage map: one byte per "branch" in the target.
//   cov[0]   = the function was entered
//   cov[i+1] = condition i was passed
using CovMap = std::vector<uint8_t>;

// Returns the "depth": how many conditions were passed (N means fully solved).
// The caller must pass a zeroed `cov` of size secret.size() + 1.
inline size_t run_target(const Bytes& in, const Bytes& secret, CovMap& cov) {
    cov[0] = 1;
    for (size_t i = 0; i < secret.size(); i++) {
        if (i >= in.size() || in[i] != secret[i]) return i;  // condition i failed
        cov[i + 1] = 1;                                       // condition i passed
    }
    return secret.size();
}