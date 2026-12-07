// target_main.cpp
#include <cstdio>
#include <string>
#include "target.h"

static Bytes parse_hex(const std::string& s) {
    Bytes out;
    for (size_t i = 0; i + 1 < s.size(); i += 2)
        out.push_back((uint8_t)std::stoi(s.substr(i, 2), nullptr, 16));
    return out;
}

// Returns 0 if the input matches the secret, 1 if it doesn't, and 2 if the usage is wrong.
int main(int argc, char** argv) {
    if (argc < 3) { fprintf(stderr, "Invalid commmand line arguments.\nusage: %s <hex_secret> <hex_input>\n", argv[0]); return 2; }
    bool ok = starts_with_secret(parse_hex(argv[2]), parse_hex(argv[1]));
    puts(ok ? "MATCH" : "no match");
    return ok ? 0 : 1;
}