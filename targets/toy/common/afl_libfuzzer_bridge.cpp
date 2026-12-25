#include <cstddef>
#include <cstdint>
#include <unistd.h>
#include <vector>

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size);

#ifdef __AFL_FUZZ_INIT
__AFL_FUZZ_INIT();
#endif

int main() {
#ifdef __AFL_HAVE_MANUAL_CONTROL
    __AFL_INIT();
#endif
#ifdef __AFL_FUZZ_TESTCASE_BUF
    unsigned char* buf = __AFL_FUZZ_TESTCASE_BUF;
    while (__AFL_LOOP(10000)) {
        size_t len = __AFL_FUZZ_TESTCASE_LEN;
        LLVMFuzzerTestOneInput(buf, len);
    }
#else
    std::vector<uint8_t> buf;
    uint8_t chunk[4096];
    ssize_t n;
    while ((n = read(STDIN_FILENO, chunk, sizeof(chunk))) > 0) {
        buf.insert(buf.end(), chunk, chunk + n);
    }
    LLVMFuzzerTestOneInput(buf.data(), buf.size());
#endif
    return 0;
}
