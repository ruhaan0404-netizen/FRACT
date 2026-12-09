// target.h
#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

using Bytes = std::vector<uint8_t>;

// Returns true only if `in` begins with the bytes in `secret`.
inline bool starts_with_secret(const Bytes& in, const Bytes& secret) {
    if (in.size() < secret.size()) return false;
    return std::equal(secret.begin(), secret.end(), in.begin());
}