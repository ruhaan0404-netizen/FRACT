#include "../common/toy_target.h"
#include <cstdint>

static volatile uint8_t g_sink = 0;

void target(const uint8_t* data, size_t size) {
    if (size < 9) return;

    if (data[0] == 0x46) {
        if (data[1] == 0x91) {
            if (data[2] == 0x2A) {
                if (data[3] == 0xD4) {
                    if (data[4] == 0x55) {
                        if (data[5] == 0x0E) {
                            if (data[6] == 0x7B) {
                                if (data[7] == 0xC3) {
                                    char buf[8] = {0};
                                    size_t idx = data[8];
                                    // Intentional bug: idx can be 8..255, overflowing buf[8].
                                    buf[idx] = 'X';
                                    g_sink = static_cast<uint8_t>(g_sink + buf[0]);
                                }
                            }
                        }
                    }
                }
            }
        }
    }
}
