// fuzzer_basic.cpp
// Build: g++ -O2 -std=c++17 fuzzer_basic.cpp -o fuzzer_basic
// Usage: ./fuzzer_basic <hex_secret> <trials> <timeout_sec_per_trial>
// e.g.   ./fuzzer_basic 41424344 10 60
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <random>
#include <string>
#include <vector>

using Bytes = std::vector<uint8_t>;

// ---- Target: succeeds only if input starts with `secret` ----
static bool target(const Bytes& in, const Bytes& secret) {
    if (in.size() < secret.size()) return false;
    return std::equal(secret.begin(), secret.end(), in.begin());
}

// ---- Hex string -> bytes ----
static Bytes parse_hex(const std::string& s) {
    Bytes out;
    for (size_t i = 0; i + 1 < s.size(); i += 2)
        out.push_back((uint8_t)std::stoi(s.substr(i, 2), nullptr, 16));
    return out;
}

static const size_t MAX_LEN = 64;  // cap so inserts can't grow inputs forever

// ---- Four mutation strategies ----
static void flip_bit(Bytes& b, std::mt19937_64& r) {
    if (b.empty()) { b.push_back((uint8_t)r()); return; }
    b[r() % b.size()] ^= (uint8_t)(1u << (r() % 8));
}
static void replace_byte(Bytes& b, std::mt19937_64& r) {
    if (b.empty()) { b.push_back((uint8_t)r()); return; }
    b[r() % b.size()] = (uint8_t)r();
}
static void insert_byte(Bytes& b, std::mt19937_64& r) {
    if (b.size() >= MAX_LEN) return;
    b.insert(b.begin() + (r() % (b.size() + 1)), (uint8_t)r());
}
static void delete_byte(Bytes& b, std::mt19937_64& r) {
    if (b.size() <= 1) return;
    b.erase(b.begin() + (r() % b.size()));
}

// Apply 1..3 random mutations to a copy of the seed
static Bytes mutate(const Bytes& seed, std::mt19937_64& r) {
    Bytes b = seed;
    int n = 1 + (int)(r() % 3);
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
        fprintf(stderr, "usage: %s <hex_secret> <trials> <timeout_sec>\n", argv[0]);
        return 1;
    }
    Bytes secret = parse_hex(argv[1]);
    int trials = atoi(argv[2]);
    double timeout = atof(argv[3]);
    Bytes seed = {0x00};  // a single dull seed byte

    printf("secret_len,trial,found,iterations,seconds\n");
    for (int t = 0; t < trials; t++) {
        std::mt19937_64 rng(std::random_device{}());
        auto start = std::chrono::steady_clock::now();
        uint64_t iters = 0;
        bool found = false;
        double elapsed = 0;

        while (true) {
            Bytes cand = mutate(seed, rng);
            iters++;
            if (target(cand, secret)) { found = true; break; }
            if ((iters & 0xFFFFF) == 0) {  // check clock every ~1M iterations
                elapsed = std::chrono::duration<double>(
                    std::chrono::steady_clock::now() - start).count();
                if (elapsed > timeout) break;
            }
        }
        elapsed = std::chrono::duration<double>(
            std::chrono::steady_clock::now() - start).count();
        printf("%zu,%d,%d,%llu,%.4f\n", secret.size(), t, found ? 1 : 0,
               (unsigned long long)iters, elapsed);
        fflush(stdout);
    }
}