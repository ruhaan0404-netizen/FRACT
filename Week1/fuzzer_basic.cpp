// fuzzer_basic.cpp
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include "target.h"

static Bytes parse_hex(const std::string& s) {
    Bytes out;
    for (size_t i = 0; i + 1 < s.size(); i += 2)
        out.push_back((uint8_t)std::stoi(s.substr(i, 2), nullptr, 16));
    return out;
}

static const size_t MAX_LEN = 64;  // stops inserts from growing inputs forever

//Flip one random bit of one random byte.
static void flip_bit(Bytes& b, std::mt19937_64& r) {
    if (b.empty()) { b.push_back((uint8_t)r()); return; }
    b[r() % b.size()] ^= (uint8_t)(1u << (r() % 8));
}
//Overwrite one random byte with a random value.
static void replace_byte(Bytes& b, std::mt19937_64& r) {
    if (b.empty()) { b.push_back((uint8_t)r()); return; }
    b[r() % b.size()] = (uint8_t)r();
}
//Insert a random byte at a random position (0..size inclusive).
static void insert_byte(Bytes& b, std::mt19937_64& r) {
    if (b.size() >= MAX_LEN) return;
    b.insert(b.begin() + (r() % (b.size() + 1)), (uint8_t)r());
}
//Delete one random byte (never empties the input).
static void delete_byte(Bytes& b, std::mt19937_64& r) {
    if (b.size() <= 1) return;
    b.erase(b.begin() + (r() % b.size()));
}

// Copy the seed, then apply 1 to 8 randomly chosen mutations.
static Bytes mutate(const Bytes& seed, std::mt19937_64& r) {
    Bytes b = seed;
    int n = 1 + (int)(r() % 8);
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

int main(int argc, char** argv) {
    if (argc < 4) {
        fprintf(stderr, "usage: %s <trials> <timeout_sec> <hex_secret>...\n", argv[0]);
        return 1;
    }
    int trials = atoi(argv[1]);
    double timeout = atof(argv[2]);
    const Bytes seed = {0x00};            // one dull starting byte

    std::mt19937_64 rng(std::random_device{}());
    printf("secret_len,trial,found,iterations,seconds\n");   // header printed once

    for (int a = 3; a < argc; a++) {
        Bytes secret = parse_hex(argv[a]);
        for (int t = 0; t < trials; t++) {
            auto start = std::chrono::steady_clock::now();
            auto elapsed = [&] {
                return std::chrono::duration<double>(
                    std::chrono::steady_clock::now() - start).count();
            };
            uint64_t iters = 0;
            bool found = false;

            while (true) {
                Bytes cand = mutate(seed, rng);
                iters++;
                if (starts_with_secret(cand, secret)) { found = true; break; }
                // Reading the clock is slow, so only check every ~1M iterations.
                if ((iters & 0xFFFFF) == 0 && elapsed() > timeout) break;
            }
            printf("%zu,%d,%d,%llu,%.4f\n", secret.size(), t, found ? 1 : 0,
                   (unsigned long long)iters, elapsed());
            fflush(stdout);
        }
    }
}