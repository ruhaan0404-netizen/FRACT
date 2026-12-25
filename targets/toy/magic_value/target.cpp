#include "../common/toy_target.h"
#include <cstdint>
#include <cstring>

static volatile uint8_t g_sink = 0;

void target(const uint8_t* data, size_t size) {
    if (size < 6) return;

    // 4-byte magic header ("FRAC" in little-endian: 0x46, 0x52, 0x41, 0x43).
    uint32_t magic = 0;
    std::memcpy(&magic, data, sizeof(magic));
    if (magic != 0x43415246u) return;

    size_t n = data[4];
    if (5 + n > size) return;

    char buf[8];
    // Intentional bug: n is only bounded by size <= 255, not sizeof(buf).
    std::memcpy(buf, data + 5, n);
    g_sink = static_cast<uint8_t>(g_sink + static_cast<uint8_t>(buf[0]));
}
