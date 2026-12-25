#include <cstddef>
#include <cstdint>

static volatile int g_sink = 0;

__attribute__((noinline)) void B() {
    g_sink += 11;
}

__attribute__((noinline)) void C() {
    g_sink += 23;
}

// Branchless parity selection so both even and odd inputs execute the exact
// same basic blocks inside target(), B(), and C(), differing only in order:
//   even (first = 0): B() -> C()
//   odd  (first = 1): C() -> B()
void target(const uint8_t* data, size_t size) {
    if (size == 0) return;
    int first = data[0] & 1;
    for (int step = 0; step < 2; ++step) {
        int which = step ^ first;
        if (which == 0) {
            B();
        } else {
            C();
        }
    }
}
