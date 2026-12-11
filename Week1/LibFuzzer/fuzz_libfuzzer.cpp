// fuzz_libfuzzer.cpp - libFuzzer harness. libFuzzer supplies main() and calls this
// function once per generated input.
#include "parser.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    parse_stream(data, size);
    return 0;   // must always return 0
}
