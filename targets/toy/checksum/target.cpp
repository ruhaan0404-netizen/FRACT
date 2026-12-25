#include "../common/toy_target.h"
#include <cstdint>
#include <cstdlib>
#include <cstring>

static volatile uint8_t g_sink = 0;

static uint16_t compute_checksum(const uint8_t* payload, size_t len) {
    uint16_t sum = 0x1357u;
    for (size_t i = 0; i < len; ++i) {
        sum = static_cast<uint16_t>((sum * 31u) ^ payload[i]);
    }
    return sum;
}

void target(const uint8_t* data, size_t size) {
    if (size < 4) return;

    size_t len = data[0];
    if (len == 0 || 3 + len > size) return;

    uint16_t expected = static_cast<uint16_t>(data[1]) |
                        (static_cast<uint16_t>(data[2]) << 8);
    const uint8_t* payload = data + 3;

    if (compute_checksum(payload, len) != expected) return;

    uint8_t* buf = static_cast<uint8_t*>(std::malloc(16));
    if (!buf) return;
    // Intentional bug: copies len bytes into a fixed 16-byte heap buffer.
    std::memcpy(buf, payload, len);
    g_sink = static_cast<uint8_t>(g_sink + buf[0]);
    std::free(buf);
}
