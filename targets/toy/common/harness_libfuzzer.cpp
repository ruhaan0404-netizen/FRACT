#include <cstddef>
#include <cstdint>
#include "toy_target.h"

extern "C" int LLVMFuzzerTestOneInput(const uint8_t* data, size_t size) {
    target(data, size);
    return 0;
}
