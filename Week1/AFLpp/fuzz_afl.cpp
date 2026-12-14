// fuzz_afl.cpp - AFL++ harness (persistent mode) for the same parser used with libFuzzer.
// Build with afl-clang-fast++ (see run_afl.sh). Run under afl-fuzz with seeds as input.
#include <cstddef>
#include <cstdint>
#include <unistd.h>
#include "parser.h"

__AFL_FUZZ_INIT();   // sets up the shared-memory input buffer used below

int main() {
#ifdef __AFL_HAVE_MANUAL_CONTROL
    __AFL_INIT();    // start the fork server here, after program start-up work is done
#endif
    unsigned char* buf = __AFL_FUZZ_TESTCASE_BUF;     // AFL++ writes each test case here

    // Persistent mode: run up to 10000 test cases in this one process before re-forking.
    while (__AFL_LOOP(10000)) {
        size_t len = __AFL_FUZZ_TESTCASE_LEN;         // length of the current test case
        parse_stream(buf, len);
    }
    return 0;
}
