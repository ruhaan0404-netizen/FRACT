// mutators.h - the four mutation strategies, shared by every fuzzer in this project.
#pragma once
#include <cstddef>
#include <cstdint>
#include <random>
#include <vector>

using Bytes = std::vector<uint8_t>;
using Rng = std::mt19937_64;

constexpr size_t MAX_LEN = 64;  // stops inserts from growing inputs forever

// 1. Flip one random bit of one random byte.
inline void flip_bit(Bytes& b, Rng& r) {
    if (b.empty()) { b.push_back((uint8_t)r()); return; }
    b[r() % b.size()] ^= (uint8_t)(1u << (r() % 8));
}
// 2. Overwrite one random byte with a random value.
inline void replace_byte(Bytes& b, Rng& r) {
    if (b.empty()) { b.push_back((uint8_t)r()); return; }
    b[r() % b.size()] = (uint8_t)r();
}
// 3. Insert a random byte at a random position (0..size inclusive).
inline void insert_byte(Bytes& b, Rng& r) {
    if (b.size() >= MAX_LEN) return;
    b.insert(b.begin() + (r() % (b.size() + 1)), (uint8_t)r());
}
// 4. Delete one random byte (never empties the input).
inline void delete_byte(Bytes& b, Rng& r) {
    if (b.size() <= 1) return;
    b.erase(b.begin() + (r() % b.size()));
}

// Copy `parent`, then apply between 1 and `max_stack` randomly chosen mutations.
inline Bytes mutate(const Bytes& parent, Rng& r, int max_stack) {
    Bytes b = parent;
    int n = 1 + (int)(r() % (uint64_t)max_stack);
    for (int i = 0; i < n; i++) {
        switch (r() % 4) {
            case 0: flip_bit(b, r);     break;
            case 1: replace_byte(b, r); break;
            case 2: insert_byte(b, r);  break;
            case 3: delete_byte(b, r);  break;
        }
    }
    return b;
}