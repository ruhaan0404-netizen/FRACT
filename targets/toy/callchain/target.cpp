#include "../common/toy_target.h"
#include <cstdint>
#include <cstdlib>
#include <cstring>

static volatile uint8_t g_sink = 0;

__attribute__((noinline)) static void sink_write(const uint8_t* p, size_t n) {
    uint8_t* heap_buf = static_cast<uint8_t*>(std::malloc(12));
    if (!heap_buf) return;
    // Intentional bug: n can exceed 12 bytes when payload is longer than 12.
    std::memcpy(heap_buf, p, n);
    g_sink = static_cast<uint8_t>(g_sink + heap_buf[0]);
    std::free(heap_buf);
}

__attribute__((noinline)) static void stage5_commit(const uint8_t* data, size_t size) {
    if (size < 6) return;
    if (data[4] == 0x77) {
        size_t n = data[5];
        if (6 + n <= size && n > 0) {
            sink_write(data + 6, n);
        }
    }
}

__attribute__((noinline)) static void stage4_transform(const uint8_t* data, size_t size) {
    if (size >= 4 && data[3] == 0x22) {
        stage5_commit(data, size);
    }
}

__attribute__((noinline)) static void stage3_dispatch(const uint8_t* data, size_t size) {
    if (size >= 3 && data[2] == 0x11) {
        stage4_transform(data, size);
    }
}

__attribute__((noinline)) static void stage2_validate(const uint8_t* data, size_t size) {
    if (size >= 2 && data[1] == 0x55) {
        stage3_dispatch(data, size);
    }
}

__attribute__((noinline)) static void stage1_parse(const uint8_t* data, size_t size) {
    if (size >= 1 && data[0] == 0xAA) {
        stage2_validate(data, size);
    }
}

void target(const uint8_t* data, size_t size) {
    stage1_parse(data, size);
}
